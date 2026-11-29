#include <cstdlib>
#include <fstream>
#include <iostream>
#include <limits>
#include <set>

#include "training.h"
using namespace joy;
int checks = 0;
void check(bool condition, const char *name) {
  ++checks;
  if (!condition) {
    std::cerr << "FAIL: " << name << '\n';
    std::exit(1);
  }
}
bool near(double a, double b, double epsilon = 0.0001) { return std::abs(a - b) < epsilon; }
void validateCurves() {
  for (auto curve : {ResponseCurve::Linear, ResponseCurve::SlowStart, ResponseCurve::QuickStart, ResponseCurve::S, ResponseCurve::ReverseS}) {
    for (float strength : {0.0f, 0.5f, 1.0f}) {
      check(near(curveValue(0, curve, strength), 0) && near(curveValue(1, curve, strength), 1), "every curve preserves center and maximum speed");
      float previous = 0;
      for (int i = 0; i <= 100; ++i) {
        const float x = i / 100.0f, y = curveValue(x, curve, strength);
        check(std::isfinite(y) && y >= 0 && y <= 1 && y >= previous, "curve is bounded and monotonic");
        if (strength == 0 || curve == ResponseCurve::Linear) check(near(x, y), "zero strength and Linear preserve proportional input");
        if (curve == ResponseCurve::S || curve == ResponseCurve::ReverseS)
          check(near(y + curveValue(1 - x, curve, strength), 1), "S families are symmetric around the midpoint");
        previous = y;
      }
    }
    const auto zero = responseStick({0.05f, -0.05f}, 0.1f, curve, 1);
    check(zero.x == 0 && zero.y == 0, "all curves retain radial deadzone");
    const auto full = responseStick({-1, 1}, 0.1f, curve, 1);
    check(near(std::hypot(full.x, full.y), 1) && near(full.x, -full.y), "all curves saturate radially and preserve diagonal direction");
    const auto linear = responseStick({0.3f, 0.4f}, 0.1f, curve, 0);
    check(near(linear.x, 4.0 / 15) && near(linear.y, 16.0 / 45), "zero strength matches existing radial mapping");
  }
  check(near(curveValue(0.25f, ResponseCurve::SlowStart, 1), 1 - std::sqrt(15.0) / 4), "strongest slow start follows unit circle centered at zero one");
  check(near(curveValue(0.25f, ResponseCurve::QuickStart, 1), std::sqrt(7.0) / 4), "strongest quick start follows unit circle centered at one zero");
  check(near(curveValue(0.25f, ResponseCurve::SlowStart, 0.5f), 0.126549863) && near(curveValue(0.25f, ResponseCurve::QuickStart, 0.5f), 0.429138523),
        "half strength produces a 45 degree circular arc");
  for (float strength : {0.01f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    const double angle = strength * std::acos(-1.0) / 2, c = (1 + 1 / std::tan(angle / 2)) / 2;
    const double radius2 = c * c + (1 - c) * (1 - c);
    for (int i = 0; i <= 100; ++i) {
      const float x = i / 100.0f, slow = curveValue(x, ResponseCurve::SlowStart, strength), quick = curveValue(x, ResponseCurve::QuickStart, strength);
      const double slowDistance2 = (x - 1 + c) * (x - 1 + c) + (slow - c) * (slow - c);
      const double quickDistance2 = (x - c) * (x - c) + (quick - 1 + c) * (quick - 1 + c);
      check(near(slowDistance2, radius2, 0.0001) && near(quickDistance2, radius2, 0.0001),
            "each output lies on the circle fixed by the two endpoints and "
            "strength");
      check(near(slow + curveValue(1 - x, ResponseCurve::QuickStart, strength), 1), "slow and quick arcs are centrally symmetric as a pair");
      check(near(curveValue(1 - slow, ResponseCurve::SlowStart, strength), 1 - x), "slow arc is symmetric about the descending diagonal");
      check(near(curveValue(1 - quick, ResponseCurve::QuickStart, strength), 1 - x), "quick arc is symmetric about the descending diagonal");
      if (i > 0 && i < 100)
        check(slow < x && quick > x,
              "circular arcs retain fixed convexity and stay on opposite sides "
              "of linear");
    }
  }
  check(near(curveValue(0.01f, ResponseCurve::QuickStart, 1), std::sqrt(0.0199)) && curveValue(0.01f, ResponseCurve::QuickStart, 1) < 0.15f,
        "quarter circle reduces the old power curve's large initial output");
  check(near(curveValue(0.0001f, ResponseCurve::SlowStart, 1) / 1.0e-8, 0.5, 0.0001), "small slow-arc input survives subtraction cancellation");
  for (auto curve : {ResponseCurve::SlowStart, ResponseCurve::QuickStart})
    check(near(curveValue(0.25f, curve, 1.0e-8f), 0.25, 0.000001),
          "tiny strength converges smoothly to linear without huge-radius "
          "precision loss");
  check(near(curveValue(0.25f, ResponseCurve::S, 1), 1.0 / 82), "full S strength produces clearly reduced quarter-travel output");
  check(near(curveValue(0.25f, ResponseCurve::ReverseS, 1), 0.43176513), "full reverse S strength produces clearly raised quarter-travel output");
  check(curveValue(0.25f, ResponseCurve::S, 1) < 0.05f && curveValue(0.05f, ResponseCurve::ReverseS, 1) > 0.30f,
        "100 percent strength provides a broad nonlinear range");
  for (float strength : {0.0f, 0.25f, 0.5f, 0.75f, 1.0f}) {
    for (float x : {0.1f, 0.25f, 0.5f, 0.75f, 0.9f}) {
      const float shaped = curveValue(x, ResponseCurve::S, strength);
      check(near(curveValue(shaped, ResponseCurve::ReverseS, strength), x),
            "S and reverse S are mathematical inverses away from float "
            "precision limits");
    }
  }
  const float sSlope = (curveValue(0.501f, ResponseCurve::S, 1) - curveValue(0.499f, ResponseCurve::S, 1)) / 0.002f;
  const float reverseSlope = (curveValue(0.501f, ResponseCurve::ReverseS, 1) - curveValue(0.499f, ResponseCurve::ReverseS, 1)) / 0.002f;
  check(near(sSlope, 4, 0.001) && near(reverseSlope, 0.25, 0.001), "strongest S has steep center and reverse S has a flat center");
  for (auto curve : {ResponseCurve::SlowStart, ResponseCurve::S})
    check(curveValue(0.25f, curve, 1) < curveValue(0.25f, curve, 0.5f) && curveValue(0.25f, curve, 0.5f) < 0.25f,
          "more strength further suppresses slow/S initial input");
  for (auto curve : {ResponseCurve::QuickStart, ResponseCurve::ReverseS})
    check(curveValue(0.25f, curve, 1) > curveValue(0.25f, curve, 0.5f) && curveValue(0.25f, curve, 0.5f) > 0.25f,
          "more strength further increases quick/reverse S initial input");
  const auto diagonal = responseStick({0.3f, 0.4f}, 0.1f, ResponseCurve::SlowStart, 1);
  const double radialOutput = 1 - std::sqrt(65.0) / 9;
  check(near(diagonal.x, radialOutput * 0.6) && near(diagonal.y, radialOutput * 0.8), "circular curve maps radius while preserving the 3:4 direction");
  check(responseStick({std::numeric_limits<float>::quiet_NaN(), 0}, 0.1f, ResponseCurve::QuickStart, 1).x == 0,
        "invalid raw input cannot reach curve or camera");
}
void validateTargets(const Session &s, int count) {
  check(s.targets().size() == static_cast<size_t>(count), "live target count is preserved");
  std::set<int> cells;
  for (const auto &t : s.targets()) check(cells.insert(t.cell).second, "targets occupy distinct cells");
  for (size_t i = 0; i < s.targets().size(); ++i)
    for (size_t j = i + 1; j < s.targets().size(); ++j) {
      const auto delta = s.targets()[i].position - s.targets()[j].position;
      check(std::sqrt(dot(delta, delta)) > s.targets()[i].radius + s.targets()[j].radius, "target spheres never overlap");
    }
}
int main() {
  validateCurves();
  TriggerLatch trigger;
  check(!trigger.update(0), "released trigger does not fire");
  check(!trigger.update(0.24f), "trigger travel below 25 percent does not fire");
  check(trigger.update(0.3f), "a shallow trigger press fires before half travel");
  for (int i = 0; i < 100; ++i) check(!trigger.update(1), "held trigger does not auto-fire");
  check(!trigger.update(0.16f) && !trigger.update(0.3f), "trigger jitter without release does not refire");
  check(!trigger.update(0.14f) && trigger.update(0.3f), "release below 15 percent rearms another shallow press");
  check(!trigger.update(0) && trigger.update(1), "a digital trigger still fires on the next press");
  check(near(linearStick({0.05f, -0.05f}, 0.1f).x, 0), "radial deadzone suppresses center drift");
  check(near(linearStick({0.55f, 0}, 0.1f).x, 0.5), "half effective travel gives half speed");
  const auto diagonal = linearStick({1, 1}, 0.1f);
  check(near(std::hypot(diagonal.x, diagonal.y), 1), "diagonal speed saturates radially");
  check(near(linearStick({-1, 0}, 0.1f).x, -1), "negative full deflection gives negative full speed");
  Camera one, many;
  one.turn({0.5f, 0}, 360, 240, 0.5f);
  for (int i = 0; i < 50; ++i) many.turn({0.5f, 0}, 360, 240, 0.01f);
  check(near(one.yaw, radians(90)), "half stick at 360 deg/s turns 90 degrees in half second");
  check(near(one.yaw, many.yaw), "rotation is independent of frame subdivision");
  Camera vertical;
  vertical.turn({0, -1}, 360, 240, 10);
  check(near(vertical.pitch, radians(85)), "vertical camera clamp");
  Camera measured;
  auto velocity = angularVelocity(measured.turn({0.5f, 0}, 360, 240, 0.1f), 0.1);
  check(near(velocity.x, 180, 0.001) && near(velocity.y, 0), "measured horizontal velocity uses applied camera motion");
  for (int i = 0; i < 50; ++i) {
    velocity = angularVelocity(measured.turn({0.5f, 0}, 360, 240, 0.01f), 0.01);
    check(near(velocity.x, 180, 0.002), "measured speed is stable across finer frame subdivisions");
  }
  velocity = angularVelocity(measured.turn({-0.5f, 0}, 360, 240, 0.02f), 0.02);
  check(near(velocity.x, -180, 0.001), "negative velocity and different frame time");
  measured = {};
  velocity = angularVelocity(measured.turn({0.3f, -0.4f}, 360, 240, 0.1f), 0.1);
  check(near(velocity.x, 108, 0.001) && near(velocity.y, 96, 0.001), "diagonal velocity reports independent signed axes");
  measured = {};
  velocity = angularVelocity(measured.turn({0, 0.5f}, 360, 240, 0.1f, true), 0.1);
  check(near(velocity.y, 120, 0.001), "vertical inversion is included in measured velocity");
  measured = {0, radians(84)};
  velocity = angularVelocity(measured.turn({0, -1}, 360, 240, 0.1f), 0.1);
  check(near(velocity.y, 10, 0.001), "partial pitch clamp reports only the actual one degree moved");
  velocity = angularVelocity(measured.turn({0, -1}, 360, 240, 0.1f), 0.1);
  check(near(velocity.y, 0), "pitch at limit has zero actual speed despite held stick");
  velocity = angularVelocity(measured.turn({0, 1}, 360, 240, 0.1f), 0.1);
  check(near(velocity.y, -240, 0.001), "leaving pitch limit restores signed speed");
  measured = {radians(179), 0};
  velocity = angularVelocity(measured.turn({1, 0}, 360, 240, 0.1f), 0.1);
  check(measured.yaw < 0 && near(velocity.x, 360, 0.001), "positive yaw wrap preserves actual speed");
  measured = {radians(-179), 0};
  velocity = angularVelocity(measured.turn({-1, 0}, 360, 240, 0.1f), 0.1);
  check(measured.yaw > 0 && near(velocity.x, -360, 0.001), "negative yaw wrap preserves actual speed");
  measured = {};
  velocity = angularVelocity(measured.turn({1, 0}, 900, 240, 1), 1);
  check(near(velocity.x, 900, 0.001), "multiple turns per frame are not lost to wrapped-angle subtraction");
  // A future nonlinear mapping supplies the processed value; measurement knows
  // no curve.
  measured = {};
  velocity = angularVelocity(measured.turn({0.125f, 0}, 360, 240, 0.2f), 0.2);
  check(near(velocity.x, 45, 0.001), "arbitrary processed input is measured after mapping");
  measured = {};
  const auto moved = measured.rotateDegrees({8, -4});
  velocity = angularVelocity(moved, 0.02);
  check(near(velocity.x, 400, 0.001) && near(velocity.y, -200, 0.001), "direct mouse-style angle changes share measured rotation path");
  velocity = angularVelocity(measured.turn({}, 360, 240, 0.1f), 0.1);
  check(near(velocity.x, 0) && near(velocity.y, 0), "stopped camera reports zero without stale motion");
  for (float dt : {0.0f, -1.0f, std::numeric_limits<float>::infinity(), std::numeric_limits<float>::quiet_NaN()}) {
    const Camera before = measured;
    velocity = angularVelocity(measured.turn({1, 1}, 360, 240, dt), dt);
    check(near(velocity.x, 0) && near(velocity.y, 0) && near(measured.yaw, before.yaw) && near(measured.pitch, before.pitch),
          "invalid frame time neither moves camera nor generates velocity");
  }
  check(rayHitsSphere({}, {0, 0, 1}, {0, 0, 12}, 0.2f), "center ray hits");
  check(!rayHitsSphere({}, {0, 0, 1}, {1, 0, 12}, 0.2f), "ray misses off-axis sphere");
  check(!rayHitsSphere({}, {0, 0, -1}, {0, 0, 12}, 0.2f), "sphere behind ray cannot be hit");
  check(!rayHitsSphere({}, {}, {0, 0, 12}, 0.2f), "zero ray cannot hit");
  Config c;
  c.targetScale = 1.5f;
  for (Mode mode : {Mode::Gridshot, Mode::Sixshot}) {
    Session s(42);
    s.reset(mode, c);
    const int count = mode == Mode::Gridshot ? 3 : 6;
    validateTargets(s, count);
    check(!s.shoot(s.targets()[0].position) && s.stats().shots == 0, "ready cannot fire");
    s.start();
    for (int i = 0; i < 200; ++i) {
      const auto before = s.targets()[0];
      check(s.shoot(before.position), "aiming at target center hits");
      check(s.targets()[0].cell != before.cell, "replacement moves to a different cell");
      validateTargets(s, count);
    }
    check(s.stats().hits == 200 && s.stats().shots == 200, "successful shots counted exactly once");
    check(!s.shoot({0, 0, -1}), "backwards shot misses");
    check(near(s.stats().accuracy(), 20000.0 / 201), "accuracy includes misses");
    s.tick(2);
    s.pause();
    s.tick(10);
    check(near(s.stats().elapsed, 2), "paused time is excluded");
    check(!s.shoot(s.targets()[0].position) && s.stats().shots == 201, "paused input cannot shoot");
    s.resume();
    s.tick(1000);
    check(s.phase() == Phase::Finished && near(s.stats().elapsed, 60), "round finishes exactly at configured duration");
    check(!s.shoot(s.targets()[0].position) && s.stats().shots == 201, "finished round cannot shoot");
    const auto milliseconds = millisecondsPerHit(s.stats().elapsed, s.stats().hits);
    check(milliseconds && near(*milliseconds, 300), "200 hits in 60 active seconds average 300 milliseconds per hit");
    check(!millisecondsPerHit(s.stats().elapsed, 0), "a round without hits has no time per hit");
    check(!millisecondsPerHit(0, s.stats().hits), "a round without elapsed time has no time per hit");
    s.reset(mode, c);
    check(s.stats().shots == 0 && near(s.stats().elapsed, 0), "restart clears round stats");
  }
  for (Mode mode : {Mode::GlideTrack, Mode::StrafeRecover}) {
    Config config;
    config.duration = 15;
    Session score(23), path(23);
    score.reset(mode, config);
    path.reset(mode, config);
    const Vec3 initial = score.targets().at(0).position;
    score.tick(1, initial, initial);
    check(score.targets().size() == 1 && score.stats().elapsed == 0, "tracking countdown freezes the single target and score");
    score.start();
    path.start();
    check(!score.shoot(initial) && score.stats().shots == 0, "tracking ignores shots");
    for (int frame = 0; frame < 360; ++frame) {
      const Vec3 before = path.targets()[0].position;
      path.tick(1.0 / 120);
      score.tick(1.0 / 120, before, path.targets()[0].position);
    }
    const auto tracked = score.stats().tracking;
    check(near(tracked.secondsOnTarget, 3) && near(tracked.longestStreak, 3),
          "staying on the moving target scores elapsed seconds without "
          "replacing it");
    if (mode == Mode::StrafeRecover) {
      check(tracked.turnSeconds > 0 && near(tracked.turnRate(), 100), "perfect aim also scores in turn windows");
    }
    score.pause();
    const Vec3 pausedTarget = score.targets()[0].position;
    score.tick(5, {0, 0, -1}, {0, 0, -1});
    check(near(score.stats().elapsed, 3) && near(score.targets()[0].position.x, pausedTarget.x), "pause freezes tracking clock and path");
    score.resume();
    score.tick(100, {0, 0, -1}, {0, 0, -1});
    check(score.phase() == Phase::Finished && near(score.stats().elapsed, 15), "tracking finishes at exact round duration");
    check(near(score.stats().tracking.secondsOnTarget, 3) && near(score.stats().trackingRate(), 20),
          "off-target time and clipped final frame count towards denominator");
    if (mode == Mode::StrafeRecover) {
      check(score.stats().tracking.turnSeconds > tracked.turnSeconds && near(score.stats().tracking.turnSecondsOnTarget, tracked.turnSecondsOnTarget),
            "missed turns contribute only to denominator");
    }
    score.reset(mode, config);
    check(score.stats().tracking.secondsOnTarget == 0 && score.stats().tracking.longestStreak == 0, "restart clears tracking stats");
    auto fixedAim = [&](int fps) {
      Session attempt(67);
      attempt.reset(mode, config);
      attempt.start();
      double lastYaw = 0;
      for (int frame = 0; frame < fps * 15; ++frame) {
        attempt.tick(1.0 / fps, {0, 0, 1}, {0, 0, 1});
        const auto position = attempt.targets().front().position;
        const double yaw = std::atan2(position.x, position.z) / radians(1);
        const double pitch = std::atan2(position.y, std::hypot(position.x, position.z)) / radians(1);
        const double bound = mode == Mode::GlideTrack ? 30.0 : 28.0;
        const double maxSpeed = mode == Mode::GlideTrack ? 45.0 : 80.0;
        check(std::abs(yaw) <= bound + 0.001 && std::abs(yaw - lastYaw) * fps <= maxSpeed + 0.02, "tracking stays in bounds without angular jumps");
        check(std::abs(pitch) <= (mode == Mode::GlideTrack ? 8.001 : 0.001), "tracking respects vertical movement range");
        lastYaw = yaw;
      }
      return attempt;
    };
    const auto at60 = fixedAim(60), at144 = fixedAim(144);
    const auto displacement = at60.targets().front().position - at144.targets().front().position;
    check(dot(displacement, displacement) < 1e-8, "seeded trajectory is independent of update frequency");
    check(near(at60.stats().trackingRate(), at144.stats().trackingRate(), 0.5),
          "time-based score agrees at 60 and 144 Hz within half a percentage "
          "point");
  }
  const auto temp = std::filesystem::temp_directory_path() / ("joystick-tests-" + std::to_string(std::random_device{}()));
  std::filesystem::create_directories(temp);
  c.horizontalSpeed = 420;
  c.verticalSpeed = 240;
  c.deadzone = 0.07f;
  c.invertY = true;
  c.vsync = false;
  c.curve = ResponseCurve::ReverseS;
  c.curveStrength = 0.75f;
  c.mouseCpi = 1000;
  c.mouseCmPer360 = 25.4f;
  check(near(c.mouseDegreesPerCount(), 0.036, 1e-7), "10,000 mouse counts at 1,000 CPI and 25.4 cm must turn 360 degrees");
  check(saveConfig(temp / "settings.ini", c), "save settings");
  auto loaded = loadConfig(temp / "settings.ini");
  check(near(loaded.horizontalSpeed, 420) && near(loaded.verticalSpeed, 240) && near(loaded.deadzone, 0.07) && loaded.invertY && !loaded.vsync,
        "settings round trip preserves explicitly saved turn speeds");
  check(loaded.curve == ResponseCurve::ReverseS && near(loaded.curveStrength, 0.75), "response curve and strength round trip");
  check(loaded.mouseCpi == 1000 && near(loaded.mouseCmPer360, 25.4, 1e-5), "mouse CPI and sensitivity round trip");
  for (const auto style : {Crosshair::Original, Crosshair::SmallCross, Crosshair::Dot}) {
    Config reticle;
    reticle.crosshair = style;
    check(saveConfig(temp / "settings.ini", reticle), "save crosshair style");
    check(loadConfig(temp / "settings.ini").crosshair == style, "crosshair style round trip");
  }
  for (int invalid : {-1, 3, 99}) {
    {
      std::ofstream f(temp / "settings.ini");
      f << "crosshair=" << invalid << '\n';
    }
    check(loadConfig(temp / "settings.ini").crosshair == Crosshair::Original, "invalid crosshair falls back to original");
  }
  Config badCrosshair;
  badCrosshair.crosshair = static_cast<Crosshair>(-1);
  badCrosshair.sanitize();
  check(badCrosshair.crosshair == Crosshair::Original, "invalid in-memory crosshair falls back");
  for (int width : {1280, 1920, 2560})
    for (bool fullscreen : {false, true}) {
      Config display;
      display.resolutionWidth = width;
      display.resolutionHeight = width * 9 / 16;
      display.fullscreen = fullscreen;
      check(saveConfig(temp / "settings.ini", display), "save display settings");
      const auto saved = loadConfig(temp / "settings.ini");
      check(saved.resolutionWidth == width && saved.resolutionHeight == display.resolutionHeight && saved.fullscreen == fullscreen,
            "resolution and window/fullscreen mode round trip");
    }
  {
    std::ofstream f(temp / "settings.ini");
    f << "horizontal_speed=-10\ndeadzone=9\nduration=0\nunknown=100\n";
  }
  loaded = loadConfig(temp / "settings.ini");
  check(near(loaded.horizontalSpeed, 30) && near(loaded.deadzone, 0.4) && loaded.duration == 15, "invalid config bounded safely");
  check(loaded.curve == ResponseCurve::Linear && near(loaded.curveStrength, 0.5), "legacy settings retain linear behavior");
  check(loaded.resolutionWidth == 1920 && loaded.resolutionHeight == 1080 && !loaded.fullscreen, "legacy settings default to 1080p windowed");
  check(loaded.crosshair == Crosshair::Original && Config{}.crosshair == Crosshair::Original, "legacy and default settings retain original crosshair");
  check(Config{}.horizontalSpeed == 300 && Config{}.verticalSpeed == 300 && loaded.verticalSpeed == 300, "missing turn speeds default to 300 on both axes");
  check(loaded.mouseCpi == 400 && loaded.mouseCmPer360 == 40 && near(loaded.mouseDegreesPerCount(), 0.05715, 1e-7),
        "legacy settings without mouse fields use 400 CPI and 40 cm per turn");
  {
    std::ofstream f(temp / "settings.ini");
    f << "mouse_cpi=invalid\nmouse_cm_per_360=invalid\n";
  }
  loaded = loadConfig(temp / "settings.ini");
  check(loaded.mouseCpi == 400 && loaded.mouseCmPer360 == 40, "malformed mouse settings keep the defaults");
  loaded.horizontalSpeed = std::numeric_limits<float>::quiet_NaN();
  loaded.verticalSpeed = std::numeric_limits<float>::infinity();
  loaded.mouseCpi = 0;
  loaded.mouseCmPer360 = 900;
  loaded.sanitize();
  check(loaded.horizontalSpeed == 300 && loaded.verticalSpeed == 300, "non-finite turn speeds fall back to 300 on both axes");
  check(loaded.mouseCpi == 100 && loaded.mouseCmPer360 == 500 && std::isfinite(loaded.mouseDegreesPerCount()), "mouse settings are bounded safely");
  for (auto size : {std::pair{0, 0}, std::pair{1920, 1440}, std::pair{3840, 2160}, std::pair{-1, 1080}}) {
    Config display;
    display.resolutionWidth = size.first;
    display.resolutionHeight = size.second;
    display.sanitize();
    check(display.resolutionWidth == 1920 && display.resolutionHeight == 1080, "unsupported resolution pairs fall back together");
  }
  {
    std::ofstream f(temp / "settings.ini");
    f << "resolution_width=1234\nresolution_height=999\nfullscreen=1\n";
  }
  loaded = loadConfig(temp / "settings.ini");
  check(loaded.resolutionWidth == 1920 && loaded.resolutionHeight == 1080 && loaded.fullscreen,
        "invalid persisted resolution is sanitized independently of fullscreen");
  {
    std::ofstream f(temp / "settings.ini");
    f << "response_curve=99\ncurve_strength=8\n";
  }
  loaded = loadConfig(temp / "settings.ini");
  check(loaded.curve == ResponseCurve::Linear && near(loaded.curveStrength, 1), "invalid curve falls back and strength is bounded");
  loaded.curve = static_cast<ResponseCurve>(-1);
  loaded.curveStrength = std::numeric_limits<float>::quiet_NaN();
  loaded.sanitize();
  check(loaded.curve == ResponseCurve::Linear && near(loaded.curveStrength, 0.5), "invalid in-memory curve values are sanitized");
  check(appendRecord(temp / "history.csv", {Mode::Sixshot, 10, 12, 60}), "save result");
  {
    std::ofstream f(temp / "history.csv", std::ios::app);
    f << "bad row\nGRIDSHOT,100,0,60\nSIXSHOT,1,2,-1\n";
  }
  const auto records = loadRecords(temp / "history.csv");
  check(records.size() == 1 && records[0].hits == 10 && records[0].mode == Mode::Sixshot, "history loads valid records and rejects invalid rows");
  constexpr std::int64_t completedAt = 1795920030;
  check(appendRecord(temp / "history.csv", {Mode::GlideTrack, 0, 0, 60, {42, 12, 0, 0}, completedAt}), "save dated Glide Track result");
  check(appendRecord(temp / "history.csv", {Mode::StrafeRecover, 0, 0, 60, {39.25, 4.5, 20, 11}}), "save Strafe Recover result");
  {
    std::ofstream f(temp / "history.csv", std::ios::app);
    f << "GLIDE_TRACK,60,61,0,0,0\nSTRAFE_RECOVER,60,40,7,5,6\n";
  }
  const auto mixed = loadRecords(temp / "history.csv");
  check(mixed.size() == 3 && mixed[0].hits == 10 && mixed[1].mode == Mode::GlideTrack && mixed[2].mode == Mode::StrafeRecover,
        "load mixed static and tracking history and reject impossible tracking "
        "rows");
  check(near(mixed[1].tracking.rate(60), 70) && near(mixed[2].tracking.turnRate(), 55) && near(mixed[2].tracking.secondsOnTarget, 39.25) &&
            near(mixed[2].tracking.longestStreak, 4.5),
        "tracking history keeps fractional seconds and turn scores");
  check(mixed[0].completedAt == 0 && mixed[1].completedAt == completedAt && mixed[2].completedAt == 0,
        "timestamped CSV rows round trip alongside older rows of both kinds");
  check(appendRecord(temp / "history.csv", {Mode::Gridshot, 7, 8, 60, {}, completedAt + 1}), "save dated clicking result");
  check(loadRecords(temp / "history.csv").back().completedAt == completedAt + 1, "clicking rows also keep completion times");
  {
    std::ofstream f(temp / "history.csv", std::ios::app);
    f << "GRIDSHOT,8,10,60,invalid\n";
  }
  check(loadRecords(temp / "history.csv").back().completedAt == 0, "an invalid timestamp preserves a valid score");
  RoundHistory history;
  history.records = {{Mode::Gridshot, 20, 22, 60},
                     {Mode::Gridshot, 15, 20, 60, {}, completedAt + 10},
                     {Mode::Gridshot, 20, 23, 60, {}, completedAt + 20},
                     {Mode::Gridshot, 20, 21, 30, {}, completedAt},
                     {Mode::Gridshot, 5, 9, 60, {}, completedAt + 20}};
  history.rebuildOrder();
  check(history.leaderboard == std::vector<size_t>{2, 3, 0, 1, 4}, "ranking uses hits first and breaks ties by completion time");
  check(history.timeline == std::vector<size_t>{3, 1, 2, 4}, "the line uses ascending timestamps, stable same-second order and excludes undated rounds");
  history.records = {{Mode::GlideTrack, 0, 0, 60, {30, 10, 0, 0}}, {Mode::GlideTrack, 0, 0, 30, {21, 6, 0, 0}}};
  history.rebuildOrder();
  check(history.leaderboard == std::vector<size_t>{1, 0} && history.timeline.empty(), "tracking ranks by on-target percentage, with no fabricated dates");
  std::filesystem::remove_all(temp);
  std::cout << "PASS: " << checks << " behavior checks\n";
}
