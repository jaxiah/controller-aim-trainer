#include <algorithm>
#include <chrono>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <numeric>
#include <set>
#include <string_view>

#include "snake_route.h"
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
SnakeRouteQuality verifySnakeRoute(const std::vector<SnakeCell> &cells, int seconds) {
  const size_t size = cells.size();
  check(size >= static_cast<size_t>(20 * seconds), "Snake has at least twenty steps per round second");
  const auto cellAt = [&](size_t index) { return cells[index % size]; };
  const auto stepAt = [&](size_t index) {
    const auto a = cellAt(index), b = cellAt(index + 1);
    return std::pair{b % 9 - a % 9, b / 9 - a / 9};
  };
  SnakeRouteQuality result;
  result.legal = true;
  int diagonalSteps = 0;
  std::vector<size_t> sharedPrefix(size);
  for (size_t i = 0; i < size; ++i) {
    const auto [dx, dy] = stepAt(i);
    check(cells[i] < 45 && std::max(std::abs(dx), std::abs(dy)) == 1, "Snake only steps to an adjacent cell including the seam");
    for (int offset = 1; offset < 8; ++offset) check(cells[i] != cellAt(i + offset), "Snake cells are unique in every eight-cell window");
    if (dx != 0 && dy != 0) {
      ++diagonalSteps;
      const auto a = cellAt(i);
      const int otherCornerX = a + dx, otherCornerY = a + 9 * dy;
      for (int gap = 2; gap <= 6; ++gap) {
        const auto c = cellAt(i + gap), d = cellAt(i + gap + 1);
        const bool crossing = (c == otherCornerX && d == otherCornerY) || (c == otherCornerY && d == otherCornerX);
        check(!crossing, "Snake diagonals do not cross within the visible body, including across the seam");
      }
    }

    const auto [nx, ny] = stepAt(i + 1);
    const int turn = dx * ny - dy * nx;
    result.rightTurns += turn < 0;
    result.leftTurns += turn > 0;
    int straight = 1, turning = 0;
    while (straight < 7 && stepAt(i + straight) == stepAt(i)) ++straight;
    while (turning < 6 && stepAt(i + turning) != stepAt(i + turning + 1)) ++turning;
    result.longestStraight = std::max(result.longestStraight, straight);
    result.longestTurning = std::max(result.longestTurning, turning);

    for (int length = 9; length <= 32; ++length) {
      int equal = 0;
      while (equal < length && cellAt(i + equal) == cellAt(i + length + equal)) ++equal;
      result.repeatedLoop |= equal == length;
    }

    if (i == 0) continue;
    size_t prefix = sharedPrefix[i - 1];
    while (prefix && cells[i] != cells[prefix]) prefix = sharedPrefix[prefix - 1];
    sharedPrefix[i] = prefix + (cells[i] == cells[prefix]);
  }
  const size_t period = size - sharedPrefix.back();
  check(period == size || size % period != 0, "the full Snake route is the first complete cycle");
  const int turns = result.leftTurns + result.rightTurns;
  check(100 * turns >= 25 * static_cast<int>(size) && 100 * turns <= 65 * static_cast<int>(size), "Snake turn rate is 25% to 65%");
  check(5 * result.leftTurns >= turns && 5 * result.rightTurns >= turns, "both Snake turn directions are at least one fifth of all turns");
  check(diagonalSteps > 0, "every Snake route includes diagonal movement");
  check(result.longestStraight <= 4, "Snake has at most five balls in any straight run, including across the seam");
  check(result.longestTurning <= 5 && !result.repeatedLoop, "Snake limits turn streaks and repeated loops");
  return result;
}

void writeSnakePreview(const std::vector<SnakeCell> &cells) {
  for (int i = 0; i < 32; ++i) std::cout << ' ' << cells[i] % 9 << ':' << cells[i] / 9;
  std::cout << '\n';
}

double timeSnakeRoute(unsigned seed, int seconds, bool forceFallback, SnakeRoute &route) {
  std::mt19937 random(seed);
  const auto start = std::chrono::steady_clock::now();
  route = buildSnakeRoute(random, seconds, forceFallback);
  return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now() - start).count();
}

int benchmarkSnakeRoutes(bool firstOnly) {
  std::cout << std::fixed << std::setprecision(3);
  if (firstOnly) {
    SnakeRoute route;
    const double elapsed = timeSnakeRoute(0, 300, false, route);
    verifySnakeRoute(route.cells, 300);
    std::cout << "first generation,seconds=300,seed=0,steps=" << route.cells.size() << ",ms=" << elapsed << '\n';
    check(elapsed <= 100, "first Snake generation takes at most 100 ms");
    return 0;
  }
  std::cout << "path,seconds,seed,steps,turn_percent,left_percent,right_percent,straight,turning,repeated_9_to_32_loop,fallback,ms\n";
  for (bool forceFallback : {false, true}) {
    for (int group : {0, 64}) {
      for (int seconds : {15, 60, 300}) {
        std::set<std::vector<SnakeCell>> openings;
        std::vector<double> times;
        int fallbacks = 0;
        for (unsigned seed = group; seed < static_cast<unsigned>(group + 64); ++seed) {
          SnakeRoute route;
          const double elapsed = timeSnakeRoute(seed, seconds, forceFallback, route);
          const auto quality = verifySnakeRoute(route.cells, seconds);
          const int turns = quality.leftTurns + quality.rightTurns;
          const auto size = route.cells.size();
          std::cout << (forceFallback ? "forced" : "normal") << ',' << seconds << ',' << seed << ',' << size << ',' << 100.0 * turns / size << ','
                    << 100.0 * quality.leftTurns / turns << ',' << 100.0 * quality.rightTurns / turns << ',' << quality.longestStraight << ','
                    << quality.longestTurning << ',' << quality.repeatedLoop << ',' << route.usedFallback << ',' << elapsed << '\n';
          if (seed == static_cast<unsigned>(group) || seed == static_cast<unsigned>(group + 1)) {
            std::cout << "# preview " << seconds << "s seed " << seed << (forceFallback ? " fallback" : " normal");
            writeSnakePreview(route.cells);
          }
          times.push_back(elapsed);
          fallbacks += route.usedFallback;
          openings.emplace(route.cells.begin(), route.cells.begin() + 32);
        }
        std::sort(times.begin(), times.end());
        const double p95 = times[(95 * times.size() + 99) / 100 - 1];
        std::cout << "# summary," << (forceFallback ? "forced" : "normal") << ",seconds=" << seconds << ",seeds=" << group << '-' << group + 63
                  << ",openings=" << openings.size() << ",fallbacks=" << fallbacks << ",p95_ms=" << p95 << ",max_ms=" << times.back() << '\n';
        check(openings.size() >= 48, "Snake has at least 48 distinct 32-cell openings per seed group");
        check(!forceFallback || fallbacks == 64, "forced backup benchmark uses the production fallback");
        check(p95 <= 40 && times.back() <= 100, "Snake generation meets P95 and maximum timing limits");
      }
    }
  }
  return 0;
}

void verifySnakeSession() {
  Config config;
  config.fov = 60;
  config.targetScale = 1.5f;
  config.duration = 15;
  std::mt19937 seed(654);
  const auto route = buildSnakeRoute(seed, config.duration).cells;
  Session game(654);
  Session large(654);
  game.reset(Mode::SmallSnake, config);
  large.reset(Mode::LargeSnake, config);
  const auto &targets = game.targets();
  const auto requireWindow = [&](const std::vector<SnakeCell> &cells, size_t position) {
    check(targets.size() == snakeLength && large.targets().size() == snakeLength, "both Snake drills always have eight targets");
    for (size_t i = 0; i < targets.size(); ++i) {
      const auto &target = targets[i];
      const auto expected = cells[(position + i) % cells.size()];
      check(target.cell == expected && large.targets()[i].cell == expected, "both Snake drills follow the same pre-generated route");
      check(near(target.position.x, (expected % 9 - 4) * 0.78) && near(target.position.y, (expected / 9 - 2) * 0.78) && near(target.position.z, 12) &&
                near(target.radius, 0.255),
            "Snake maps the full grid to the configured target plane and radius");
    }
  };
  const auto checkGeometry = [&] {
    const auto &tail = targets.front();
    const double focal = 1 / std::tan(radians(config.fov) / 2);
    for (size_t i = 0; i < targets.size(); ++i) {
      const auto &target = targets[i];
      const double nearZ = target.position.z - target.radius;
      const double extentX = focal * (std::abs(target.position.x) + target.radius) / nearZ;
      const double extentY = focal * (16.0 / 9) * (std::abs(target.position.y) + target.radius) / nearZ;
      check(extentX < 1 && extentY < 1, "all Snake spheres fit inside the minimum FOV at the highest scale");
      const float angularRadius = std::asin(target.radius / std::sqrt(dot(target.position, target.position)));
      for (size_t j = 0; j < i; ++j) {
        const auto &other = targets[j];
        const float otherRadius = std::asin(other.radius / std::sqrt(dot(other.position, other.position)));
        const float separation = std::acos(dot(normalized(target.position), normalized(other.position)));
        check(separation > angularRadius + otherRadius, "the spheres never overlap in the starting view at maximum size");
      }
    }
    for (size_t i = 1; i < targets.size(); ++i) {
      const auto &previous = targets[i - 1];
      const auto &target = targets[i];
      const float angle = std::acos(dot(normalized(previous.position), normalized(target.position))) / radians(1);
      const bool diagonal = previous.cell % 9 != target.cell % 9 && previous.cell / 9 != target.cell / 9;
      check(diagonal ? (angle >= 4.5 && angle <= 5.5) : (angle >= 3 && angle <= 5), "Small Snake steps remain short aim corrections");
      check(!rayHitsSphere({}, target.position, tail.position, tail.radius), "aiming at a Snake body center never hits the tail at maximum scale");
    }
  };

  requireWindow(route, 0);
  game.tick(10);
  large.tick(10);
  check(game.phase() == Phase::Ready && !game.shoot(targets.front().position) && game.stats().elapsed == 0 && game.stats().shots == 0,
        "countdown prevents elapsed time and shooting");
  check(large.phase() == Phase::Ready && !large.shoot(large.targets().front().position) && large.stats().elapsed == 0 && large.stats().shots == 0,
        "Large Snake also keeps its clock and shooting disabled during countdown");
  game.start();
  large.start();
  game.tick(1);
  large.tick(1);
  requireWindow(route, 0);
  for (size_t i = 1; i < targets.size(); ++i) {
    check(!game.shoot(targets[i].position) && !large.shoot(large.targets()[i].position), "aiming at a body target is one miss in either drill");
    requireWindow(route, 0);
  }
  check(!game.shoot({0, 0, -1}) && game.stats().shots == 8 && game.stats().hits == 0, "a blank shot and seven body shots only count as misses");
  check(!large.shoot({0, 0, -1}) && large.stats().shots == 8 && large.stats().hits == 0, "Large Snake also counts a blank shot and seven body shots as misses");
  game.pause();
  large.pause();
  game.tick(3);
  large.tick(3);
  check(game.phase() == Phase::Paused && game.stats().elapsed == 1 && !game.shoot(targets.front().position) && game.stats().shots == 8,
        "paused Snake prevents elapsed time and shooting");
  check(large.phase() == Phase::Paused && large.stats().elapsed == 1 && !large.shoot(large.targets().front().position) && large.stats().shots == 8,
        "paused Large Snake also prevents elapsed time and shooting");
  requireWindow(route, 0);
  game.resume();
  large.resume();
  for (size_t i = 0; i < 2 * route.size() + 1; ++i) {
    checkGeometry();
    const auto before = targets;
    check(game.shoot(before.front().position) && large.shoot(large.targets().front().position),
          "both tails can be hit at every step including two route seams");
    requireWindow(route, i + 1);
    for (size_t j = 0; j + 1 < targets.size(); ++j)
      check(targets[j].cell == before[j + 1].cell, "each hit preserves the seven other spheres and moves the tail forward exactly once");
    const auto oldHead = before.back().cell, newHead = targets.back().cell;
    check(std::max(std::abs(oldHead % 9 - newHead % 9), std::abs(oldHead / 9 - newHead / 9)) == 1, "new head is adjacent to the old head");
    check(game.stats().hits == static_cast<int>(i) + 1 && game.stats().shots == static_cast<int>(i) + 9, "each Snake tail hit scores exactly once");
    check(large.stats().hits == game.stats().hits && large.stats().shots == game.stats().shots, "both Snake drills count the same hits and shots");
  }
  const double focal = 1 / std::tan(radians(config.fov) / 2);
  check(focal * (4 * 0.78 + 0.255) / (12 - 0.255) < 1 && focal * (16.0 / 9) * (2 * 0.78 + 0.255) / (12 - 0.255) < 1,
        "even the outermost corner of the entire training grid fits at maximum diameter and minimum FOV");
  game.tick(100);
  large.tick(100);
  check(game.phase() == Phase::Finished && game.stats().elapsed == 15 && !game.shoot(targets.front().position), "Snake stops at the configured elapsed time");
  check(large.phase() == Phase::Finished && large.stats().elapsed == game.stats().elapsed && !large.shoot(large.targets().front().position),
        "Large Snake stops at the same elapsed time");
  requireWindow(route, 2 * route.size() + 1);

  const auto restartedRoute = buildSnakeRoute(seed, config.duration).cells;
  game.reset(Mode::SmallSnake, config);
  large.reset(Mode::LargeSnake, config);
  requireWindow(restartedRoute, 0);
  check(game.phase() == Phase::Ready && game.stats().hits == 0 && game.stats().shots == 0 && game.stats().elapsed == 0,
        "restarting Snake generates the next seeded route without consuming RNG while shooting");
  check(large.phase() == Phase::Ready && large.stats().hits == 0 && large.stats().shots == 0 && large.stats().elapsed == 0,
        "restarting Large Snake also clears the clock and score");
  config.targetScale = 0.5f;
  game.reset(Mode::SmallSnake, config);
  for (const auto &target : targets) check(near(target.radius, 0.085), "Snake uses the minimum configured target diameter too");
}

void verifyLargeSnakeGeometry() {
  constexpr int cellCount = snakeColumns * snakeRows;
  constexpr double aspect = 16.0 / 9;
  constexpr float floorY = -3.8f;
  Config config;
  for (const float scale : {0.5f, 1.0f, 1.5f}) {
    config.targetScale = scale;
    std::array<std::optional<Target>, cellCount> cells;
    Session gridshot(654);
    gridshot.reset(Mode::Gridshot, config);
    const float gridshotRadius = gridshot.targets().front().radius;
    for (unsigned seed = 654; seed < 658; ++seed) {
      Session large(seed);
      Session small(seed);
      large.reset(Mode::LargeSnake, config);
      small.reset(Mode::SmallSnake, config);
      large.start();
      small.start();
      for (int step = 0; step < snakeStepsPerSecond * config.duration; ++step) {
        const auto target = large.targets().front();
        cells.at(target.cell) = target;
        const auto smallTarget = small.targets().front();
        check(smallTarget.cell == target.cell && near(smallTarget.position.x, (target.cell % snakeColumns - 4) * 0.78) &&
                  near(smallTarget.position.y, (target.cell / snakeColumns - 2) * 0.78) && near(smallTarget.position.z, 12) &&
                  near(smallTarget.radius, 0.17 * scale),
              "Small Snake preserves the previous grid and radius at all three scales");
        check(large.shoot(target.position) && small.shoot(smallTarget.position), "both tails are hittable when gathering grid positions");
      }
      if (std::all_of(cells.begin(), cells.end(), [](const auto &target) { return target.has_value(); })) break;
    }
    double minWorldGap = std::numeric_limits<double>::infinity(), minAngularGap = minWorldGap, minFloorGap = minWorldGap;
    double maxRequiredFov = 0;
    const auto angularRadius = [](const Target &target) { return std::asin(target.radius / std::sqrt(dot(target.position, target.position))); };
    for (int i = 0; i < cellCount; ++i) {
      check(cells[i].has_value(), "actual Large Snake routes reach each logical cell");
      const auto &[center, radius, cell] = *cells[i];
      check(radius == gridshotRadius && near(radius, 0.48 * scale), "Large Snake uses Gridshot's radius at each target scale");
      check(cell == i && near(center.x, (cell % snakeColumns - 4) * 1.65) && near(center.y, (cell / snakeColumns - 2) * 1.60 + 0.20) && near(center.z, 12),
            "Large Snake maps each cell to its prescribed wider grid on the existing target plane");
      if (scale != 1.5f) continue;
      minFloorGap = std::min(minFloorGap, static_cast<double>(center.y - radius - floorY));
      const auto requiredHalfAngle = [&](double axis) { return std::atan2(axis, center.z) + std::asin(radius / std::hypot(axis, center.z)); };
      const double halfHorizontal = requiredHalfAngle(std::abs(center.x));
      const double halfVertical = requiredHalfAngle(std::abs(center.y));
      maxRequiredFov = std::max(maxRequiredFov, 2 * std::max(halfHorizontal, std::atan(aspect * std::tan(halfVertical))) / radians(1));
      for (int j = 0; j < i; ++j) {
        const auto &other = *cells[j];
        const auto separation = center - other.position;
        const double worldGap = std::sqrt(dot(separation, separation)) - radius - other.radius;
        const double angle = std::acos(std::clamp(dot(normalized(center), normalized(other.position)), -1.0f, 1.0f));
        const double angularGap = (angle - angularRadius(*cells[i]) - angularRadius(other)) / radians(1);
        minWorldGap = std::min(minWorldGap, worldGap);
        minAngularGap = std::min(minAngularGap, angularGap);
      }
    }
    if (scale == 1.5f) {
      check(minWorldGap > 0 && minAngularGap > 0, "all 990 Large Snake cell pairs have disjoint spheres and view silhouettes at maximum size");
      check(minFloorGap > 0, "every maximum-size Large Snake sphere clears the room floor");
      check(maxRequiredFov < config.fov, "the default 16:9 view fully contains all 45 maximum-size Large Snake spheres");
      std::cout << std::fixed << std::setprecision(3) << "LARGE SNAKE GEOMETRY: 45 cells, 990 pairs; minimum world gap=" << minWorldGap
                << "; angular gap=" << minAngularGap << " deg; floor clearance=" << minFloorGap << "; required horizontal FOV=" << maxRequiredFov << " deg\n";
    }
  }
}

int main(int argc, char **argv) {
  if (argc == 2 && std::string_view(argv[1]) == "--snake-route-first") return benchmarkSnakeRoutes(true);
  if (argc == 2 && std::string_view(argv[1]) == "--snake-route-benchmark") return benchmarkSnakeRoutes(false);
  for (const int seconds : {15, 60, 300}) {
    std::mt19937 seed(71), sameSeed(71);
    const auto route = buildSnakeRoute(seed, seconds);
    check(route.cells == buildSnakeRoute(sameSeed, seconds).cells, "Snake routes are deterministic for the same seed and settings");
    verifySnakeRoute(route.cells, seconds);
    const auto fallback = buildSnakeRoute(seed, seconds, true);
    check(fallback.usedFallback, "Snake can explicitly exercise its deterministic fallback");
    verifySnakeRoute(fallback.cells, seconds);
  }
  verifySnakeSession();
  verifyLargeSnakeGeometry();
  validateCurves();
  TriggerLatch trigger;
  check(!trigger.update(0), "released trigger does not fire");
  check(!trigger.update(0.29f), "trigger travel below 30 percent does not fire");
  check(trigger.update(0.30f), "trigger fires at 30 percent");
  for (int i = 0; i < 100; ++i) check(!trigger.update(1), "held trigger does not auto-fire");
  check(!trigger.update(0.26f) && !trigger.update(0.30f), "staying above 25 percent does not refire");
  check(!trigger.update(0.25f) && !trigger.update(0.29f) && trigger.update(0.30f), "release to 25 percent rearms a shot at 30 percent");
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
  const auto historyPath = temp / "history.csv";
  {
    std::ofstream f(historyPath, std::ios::app);
    f << "SNAKE,12,13,15,1795920032\n";
  }
  const auto readCsv = [&] {
    std::ifstream f(historyPath, std::ios::binary);
    return std::string(std::istreambuf_iterator<char>(f), {});
  };
  const auto legacyCsv = readCsv();
  check(appendRecord(historyPath, {Mode::SmallSnake, 8, 8, 60, {}, completedAt + 3}) &&
            appendRecord(historyPath, {Mode::LargeSnake, 14, 17, 30, {}, completedAt + 4}) &&
            appendRecord(historyPath, {Mode::LargeSnake, 0, 4, 15, {}, completedAt + 5}),
        "append new Small Snake and Large Snake records to the old CSV");
  const auto updatedCsv = readCsv();
  check(updatedCsv.starts_with(legacyCsv) && updatedCsv.find("SNAKE,8,8,60,1795920033", legacyCsv.size()) != std::string::npos &&
            updatedCsv.find("LARGE_SNAKE,14,17,30,1795920034", legacyCsv.size()) != std::string::npos,
        "the existing CSV stays intact and the two new records use their expected IDs");
  std::array<RoundHistory, static_cast<size_t>(Mode::Count)> perMode;
  for (const auto &record : loadRecords(historyPath)) perMode[static_cast<size_t>(record.mode)].records.push_back(record);
  for (const auto mode : {Mode::Gridshot, Mode::Sixshot, Mode::GlideTrack, Mode::StrafeRecover}) {
    const auto &modeRecords = perMode[static_cast<size_t>(mode)].records;
    check(!modeRecords.empty() && std::all_of(modeRecords.begin(), modeRecords.end(), [mode](const auto &record) { return record.mode == mode; }),
          "mixed Snake CSV preserves each legacy mode's own record");
  }
  auto &smallHistory = perMode[static_cast<size_t>(Mode::SmallSnake)];
  auto &largeHistory = perMode[static_cast<size_t>(Mode::LargeSnake)];
  smallHistory.rebuildOrder();
  largeHistory.rebuildOrder();
  const auto checkScore = [&](const Record &score, Mode mode, int hits, int shots, double seconds, std::int64_t timestamp) {
    check(score.mode == mode && score.hits == hits && score.shots == shots && score.seconds == seconds && score.completedAt == timestamp,
          "reloaded Snake rows keep their mode and all clicking score fields");
  };
  check(smallHistory.records.size() == 2 && largeHistory.records.size() == 2, "legacy Snake and new Small Snake stay separate from both Large Snake scores");
  check(smallHistory.leaderboard == std::vector<size_t>{0, 1} && largeHistory.leaderboard == std::vector<size_t>{0, 1},
        "both Snake modes rank by hits ahead of accuracy or recency");
  checkScore(smallHistory.records[0], Mode::SmallSnake, 12, 13, 15, completedAt + 2);
  checkScore(smallHistory.records[1], Mode::SmallSnake, 8, 8, 60, completedAt + 3);
  checkScore(largeHistory.records[0], Mode::LargeSnake, 14, 17, 30, completedAt + 4);
  checkScore(largeHistory.records[1], Mode::LargeSnake, 0, 4, 15, completedAt + 5);
  const auto &smallScore = smallHistory.records.front();
  const auto &largeScore = largeHistory.records.front();
  const auto &zeroScore = largeHistory.records.back();
  check(millisecondsPerHit(smallScore.seconds, smallScore.hits) == 1250 &&
            near(millisecondsPerHit(largeScore.seconds, largeScore.hits).value_or(0), 30000.0 / 14) && !millisecondsPerHit(zeroScore.seconds, zeroScore.hits),
        "both Snake histories use the same ms/hit calculation including no value at zero hits");
  std::filesystem::remove_all(temp);
  std::cout << "PASS: " << checks << " behavior checks\n";
}
