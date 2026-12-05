#include "training.h"

#include <algorithm>
#include <fstream>
#include <iomanip>
#include <numeric>
#include <sstream>

namespace joy {
namespace {
constexpr float largeTargetRadius = 0.48f;
constexpr float smallTargetRadius = 0.17f;

constexpr const char *recordModeId(Mode mode) {
  switch (mode) {
    case Mode::Gridshot:
      return "GRIDSHOT";
    case Mode::Sixshot:
      return "SIXSHOT";
    case Mode::GlideTrack:
      return "GLIDE_TRACK";
    case Mode::StrafeRecover:
      return "STRAFE_RECOVER";
    case Mode::SmallSnake:
      return "SNAKE";
    case Mode::LargeSnake:
      return "LARGE_SNAKE";
    case Mode::Count:
      break;
  }
  return "UNKNOWN";
}
}  // namespace

Vec2 linearStick(Vec2 raw, float deadzone) {
  if (!std::isfinite(raw.x) || !std::isfinite(raw.y)) return {};
  deadzone = std::clamp(deadzone, 0.0f, 0.95f);
  const float magnitude = std::hypot(raw.x, raw.y);
  if (magnitude <= deadzone || magnitude == 0) return {};
  const float output = (std::min(magnitude, 1.0f) - deadzone) / (1 - deadzone);
  return {raw.x / magnitude * output, raw.y / magnitude * output};
}
const char *curveName(ResponseCurve curve) {
  switch (curve) {
    case ResponseCurve::SlowStart:
      return "Slow start";
    case ResponseCurve::QuickStart:
      return "Quick start";
    case ResponseCurve::S:
      return "S";
    case ResponseCurve::ReverseS:
      return "Reverse S";
    default:
      return "Linear";
  }
}
float curveValue(float magnitude, ResponseCurve curve, float strength) {
  const float x = std::isfinite(magnitude) ? std::clamp(magnitude, 0.0f, 1.0f) : 0;
  const float s = std::isfinite(strength) ? std::clamp(strength, 0.0f, 1.0f) : 0.5f;
  if (x == 0 || x == 1 || s == 0) return x;
  const float p = 1 + 3 * s;
  switch (curve) {
    case ResponseCurve::SlowStart:
    case ResponseCurve::QuickStart: {
      // Circle angle grows from 0 to pi/2. t=tan(angle/2) avoids constructing
      // enormous circle centers near zero strength. Rationalized roots also
      // retain tiny slow-start outputs without subtracting nearly equal terms.
      const double t = std::tan(static_cast<double>(s) * 0.78539816339744830962), u = 1 - t, xd = x;
      if (curve == ResponseCurve::SlowStart) {
        const double a = xd * (u + t * xd);
        const double root = std::sqrt(u * u + 4 * t * (1 - xd) * (1 + t * xd));
        return static_cast<float>(2 * a / (1 + t + root));
      }
      const double a = xd * (1 + t * (1 - xd));
      return static_cast<float>(2 * a / (u + std::sqrt(u * u + 4 * t * a)));
    }
    case ResponseCurve::S:
    case ResponseCurve::ReverseS: {
      // Normalized powers give a broad shape range; reciprocal exponents
      // make the two families inverses, while keeping endpoints and midpoint.
      const float exponent = curve == ResponseCurve::S ? p : 1 / p;
      const float a = std::pow(x, exponent), b = std::pow(1 - x, exponent);
      return a / (a + b);
    }
    default:
      return x;
  }
}
Vec2 responseStick(Vec2 raw, float deadzone, ResponseCurve curve, float strength) {
  const auto linear = linearStick(raw, deadzone);
  if (curve == ResponseCurve::Linear) return linear;
  const float magnitude = std::hypot(linear.x, linear.y);
  if (magnitude == 0) return {};
  const float scale = curveValue(magnitude, curve, strength) / magnitude;
  return {linear.x * scale, linear.y * scale};
}
Vec3 Camera::forward() const { return {std::sin(yaw) * std::cos(pitch), std::sin(pitch), std::cos(yaw) * std::cos(pitch)}; }
Vec3 Camera::right() const { return {std::cos(yaw), 0, -std::sin(yaw)}; }
Vec3 Camera::up() const { return {-std::sin(yaw) * std::sin(pitch), std::cos(pitch), -std::cos(yaw) * std::sin(pitch)}; }
Vec2 angularVelocity(Vec2 appliedDegrees, double seconds) {
  if (!std::isfinite(seconds) || seconds <= 0 || !std::isfinite(appliedDegrees.x) || !std::isfinite(appliedDegrees.y)) return {};
  return {static_cast<float>(appliedDegrees.x / seconds), static_cast<float>(appliedDegrees.y / seconds)};
}
Vec2 Camera::rotateDegrees(Vec2 degrees) {
  if (!std::isfinite(degrees.x) || !std::isfinite(degrees.y)) return {};
  const float unwrappedYaw = yaw + radians(degrees.x);
  const float nextPitch = std::clamp(pitch + radians(degrees.y), radians(-85), radians(85));
  const Vec2 applied = {(unwrappedYaw - yaw) / radians(1), (nextPitch - pitch) / radians(1)};
  yaw = std::remainder(unwrappedYaw, 2 * pi);
  pitch = nextPitch;
  return applied;
}
Vec2 Camera::turn(Vec2 input, float horizontal, float vertical, float seconds, bool invertY) {
  if (!std::isfinite(seconds) || seconds <= 0) return {};
  return rotateDegrees({input.x * horizontal * seconds, input.y * vertical * seconds * (invertY ? 1.0f : -1.0f)});
}
float Config::mouseDegreesPerCount() const { return 360.0f * 2.54f / (mouseCpi * mouseCmPer360); }
void Config::sanitize() {
  constexpr Config defaults{};
  auto bound = [](float &value, float fallback, float low, float high) { value = std::isfinite(value) ? std::clamp(value, low, high) : fallback; };
  bound(horizontalSpeed, defaults.horizontalSpeed, 30, 900);
  bound(verticalSpeed, defaults.verticalSpeed, 30, 900);
  bound(deadzone, 0.1f, 0, 0.4f);
  bound(fov, 100, 60, 120);
  bound(targetScale, 1, 0.5f, 1.5f);
  bound(volume, 0.35f, 0, 1);
  duration = std::clamp(duration, 15, 300);
  mouseCpi = std::clamp(mouseCpi, 100, 64000);
  bound(mouseCmPer360, defaults.mouseCmPer360, 1, 500);
  if (static_cast<int>(curve) < 0 || curve >= ResponseCurve::Count) curve = ResponseCurve::Linear;
  bound(curveStrength, 0.5f, 0, 1);
  if (static_cast<int>(crosshair) < 0 || crosshair >= Crosshair::Count) crosshair = Crosshair::Original;
  if (!((resolutionWidth == 1280 && resolutionHeight == 720) || (resolutionWidth == 1920 && resolutionHeight == 1080) ||
        (resolutionWidth == 2560 && resolutionHeight == 1440))) {
    resolutionWidth = 1920;
    resolutionHeight = 1080;
  }
}
Config loadConfig(const std::filesystem::path &path) {
  Config c;
  std::ifstream file(path);
  std::string line;
  while (std::getline(file, line)) {
    const auto equals = line.find('=');
    if (equals == std::string::npos) continue;
    const auto key = line.substr(0, equals);
    std::istringstream value(line.substr(equals + 1));
    if (key == "horizontal_speed")
      value >> c.horizontalSpeed;
    else if (key == "vertical_speed")
      value >> c.verticalSpeed;
    else if (key == "deadzone")
      value >> c.deadzone;
    else if (key == "horizontal_fov")
      value >> c.fov;
    else if (key == "target_scale")
      value >> c.targetScale;
    else if (key == "volume")
      value >> c.volume;
    else if (key == "duration")
      value >> c.duration;
    else if (key == "invert_y") {
      int v = 0;
      if (value >> v) c.invertY = v != 0;
    } else if (key == "vsync") {
      int v = 1;
      if (value >> v) c.vsync = v != 0;
    } else if (key == "response_curve") {
      int v = 0;
      if (value >> v) c.curve = static_cast<ResponseCurve>(v);
    } else if (key == "curve_strength")
      value >> c.curveStrength;
    else if (key == "resolution_width")
      value >> c.resolutionWidth;
    else if (key == "resolution_height")
      value >> c.resolutionHeight;
    else if (key == "fullscreen") {
      int v = 0;
      if (value >> v) c.fullscreen = v != 0;
    } else if (key == "crosshair") {
      int v = 0;
      if (value >> v) c.crosshair = static_cast<Crosshair>(v);
    } else if (key == "mouse_cpi") {
      int v = 0;
      if (value >> v) c.mouseCpi = v;
    } else if (key == "mouse_cm_per_360") {
      float v = 0;
      if (value >> v) c.mouseCmPer360 = v;
    }
  }
  c.sanitize();
  return c;
}
bool saveConfig(const std::filesystem::path &path, const Config &config) {
  Config c = config;
  c.sanitize();
  std::ofstream f(path);
  f << std::setprecision(8) << "horizontal_speed=" << c.horizontalSpeed << "\nvertical_speed=" << c.verticalSpeed << "\ndeadzone=" << c.deadzone
    << "\nhorizontal_fov=" << c.fov << "\ntarget_scale=" << c.targetScale << "\nvolume=" << c.volume << "\nduration=" << c.duration
    << "\ninvert_y=" << c.invertY << "\nvsync=" << c.vsync << "\nresponse_curve=" << static_cast<int>(c.curve) << "\ncurve_strength=" << c.curveStrength
    << "\nresolution_width=" << c.resolutionWidth << "\nresolution_height=" << c.resolutionHeight << "\nfullscreen=" << c.fullscreen
    << "\ncrosshair=" << static_cast<int>(c.crosshair) << "\nmouse_cpi=" << c.mouseCpi << "\nmouse_cm_per_360=" << c.mouseCmPer360 << '\n';
  return bool(f);
}
const char *modeName(Mode mode) {
  switch (mode) {
    case Mode::Gridshot:
      return "GRIDSHOT";
    case Mode::Sixshot:
      return "SIXSHOT";
    case Mode::GlideTrack:
      return "GLIDE TRACK";
    case Mode::StrafeRecover:
      return "STRAFE RECOVER";
    case Mode::SmallSnake:
      return "SMALL SNAKE";
    case Mode::LargeSnake:
      return "LARGE SNAKE";
    case Mode::Count:
      break;
  }
  return "UNKNOWN";
}
const char *crosshairName(Crosshair style) {
  switch (style) {
    case Crosshair::SmallCross:
      return "Small cross";
    case Crosshair::Dot:
      return "Dot";
    default:
      return "Original";
  }
}
bool rayHitsSphere(Vec3 origin, Vec3 direction, Vec3 center, float radius) {
  direction = normalized(direction);
  if (dot(direction, direction) == 0) return false;
  const Vec3 offset = center - origin;
  const float along = dot(offset, direction);
  const float distance2 = dot(offset, offset);
  if (distance2 <= radius * radius) return true;
  return along > 0 && distance2 - along * along <= radius * radius;
}
void Session::reset(Mode mode, const Config &config) {
  Config c = config;
  c.sanitize();
  mode_ = mode;
  duration_ = c.duration;
  scale_ = c.targetScale;
  stats_ = {};
  phase_ = Phase::Ready;
  targets_.clear();
  snakeCells_.clear();
  streak_ = 0;
  onTarget_ = false;
  if (isSnake(mode_)) {
    snakeCells_ = buildSnakeRoute(random_, c.duration).cells;
    snakeTail_ = 0;
    for (int i = 0; i < snakeLength; ++i) targets_.push_back(snakeTarget(snakeCells_[i]));
    return;
  }
  if (isTracking(mode_)) {
    pitchPeriod_ = std::uniform_real_distribution<double>(5, 8)(random_);
    nextTrackingLeg(0, 0, std::bernoulli_distribution{}(random_) ? 1 : -1);
    const float halfAngle = mode_ == Mode::GlideTrack ? 1.5f : 2.5f;
    targets_.push_back({trackingPosition(0), 10 * std::sin(radians(halfAngle)) * scale_, -1});
    return;
  }
  for (int i = 0; i < (mode == Mode::Gridshot ? 3 : 6); ++i) targets_.push_back(spawn());
}
void Session::nextTrackingLeg(double start, double yaw, int direction) {
  const auto sample = [this](double low, double high) { return std::uniform_real_distribution<double>(low, high)(random_); };
  if (mode_ == Mode::GlideTrack) {
    constexpr double ramp = 0.42;
    const double destination = direction * sample(21, 30);
    const double speed = sample(15, 45);
    leg_ = {start, yaw, destination, std::abs(destination - yaw) / speed + ramp, ramp, direction};
    return;
  }

  // Each leg crosses the center. Short legs turn earlier, while longer
  // legs can use the full span. Plan the ramp before reaching the bound.
  constexpr double bound = 28, ramp = 0.06, shortest = 0.6;
  const double travelRoom = bound - direction * yaw;
  const double speed = sample(50, std::min(80.0, travelRoom / (shortest - ramp)));
  const double minDuration = std::max(shortest, std::abs(yaw) / speed + ramp);
  const double maxDuration = travelRoom / speed + ramp;
  const bool shortLeg = std::bernoulli_distribution(0.75)(random_);
  const double durationLimit = shortLeg ? std::min(0.95, maxDuration) : maxDuration;
  const double duration = sample(minDuration, std::max(minDuration, durationLimit));
  leg_ = {start, yaw, yaw + direction * speed * (duration - ramp), duration, ramp, direction};
}
Vec3 Session::trackingPosition(double time) const {
  const double t = std::clamp(time - leg_.start, 0.0, leg_.duration);
  const double tail = leg_.duration - t;
  double travel = t - leg_.ramp * 0.5;
  if (t < leg_.ramp)
    travel = t * t / (2 * leg_.ramp);
  else if (tail < leg_.ramp)
    travel = leg_.duration - leg_.ramp - tail * tail / (2 * leg_.ramp);
  const double yaw = std::lerp(leg_.from, leg_.to, travel / (leg_.duration - leg_.ramp));
  const double pitch = mode_ == Mode::GlideTrack ? 8 * std::sin(2 * pi * time / pitchPeriod_) : 0;
  return Camera{radians(static_cast<float>(yaw)), radians(static_cast<float>(pitch))}.forward() * 10;
}
Target Session::spawn(int previous) {
  const int cols = mode_ == Mode::Gridshot ? 5 : 9, rows = 5;
  std::vector<int> free;
  for (int cell = 0; cell < cols * rows; ++cell) {
    if (cell == previous) continue;
    bool occupied = false;
    for (const auto &t : targets_)
      if (t.cell == cell) occupied = true;
    if (!occupied) free.push_back(cell);
  }
  const int cell = free[std::uniform_int_distribution<int>(0, static_cast<int>(free.size()) - 1)(random_)];
  const float stepX = mode_ == Mode::Gridshot ? 1.8f : 1.0f, stepY = mode_ == Mode::Gridshot ? 1.55f : 1.15f;
  const float radius = mode_ == Mode::Gridshot ? largeTargetRadius : smallTargetRadius;
  return {{(cell % cols - (cols - 1) * 0.5f) * stepX, (cell / cols - (rows - 1) * 0.5f) * stepY, 12}, radius * scale_, cell};
}
void Session::start() {
  if (phase_ == Phase::Ready) phase_ = Phase::Running;
}
Target Session::snakeTarget(SnakeCell cell) const {
  const bool large = mode_ == Mode::LargeSnake;
  const float stepX = large ? 1.65f : 0.78f;
  const float stepY = large ? 1.60f : 0.78f;
  const float centerY = large ? 0.20f : 0.0f;
  const float radius = large ? largeTargetRadius : smallTargetRadius;
  const float x = (cell % snakeColumns - (snakeColumns - 1) * 0.5f) * stepX;
  const float y = (cell / snakeColumns - (snakeRows - 1) * 0.5f) * stepY;
  return {{x, y + centerY, 12}, radius * scale_, cell};
}
void Session::advanceTracking(double end, double frameSeconds, Vec3 aimBefore, Vec3 aimAfter) {
  constexpr double sampleInterval = 1.0 / 240;
  auto &tracking = stats_.tracking;
  auto &target = targets_.front();
  double time = stats_.elapsed;
  while (time < end) {
    if (time >= leg_.end()) nextTrackingLeg(leg_.end(), leg_.to, -leg_.direction);
    const double next = std::min({time + sampleInterval, leg_.end(), end});
    const double middle = (time + next) * 0.5;
    const float fraction = static_cast<float>((middle - stats_.elapsed) / frameSeconds);
    const Vec3 aim = aimBefore + (aimAfter - aimBefore) * fraction;
    const bool hit = rayHitsSphere({}, aim, trackingPosition(middle), target.radius);
    const double step = next - time;
    if (hit) {
      tracking.secondsOnTarget += step;
      streak_ += step;
      tracking.longestStreak = std::max(tracking.longestStreak, streak_);
    } else {
      streak_ = 0;
    }
    if (mode_ == Mode::StrafeRecover && leg_.start > 0) {
      const double turnStep = std::max(0.0, std::min(next, leg_.start + 0.5) - time);
      tracking.turnSeconds += turnStep;
      if (hit) tracking.turnSecondsOnTarget += turnStep;
    }
    time = next;
  }
  target.position = trackingPosition(end);
  onTarget_ = rayHitsSphere({}, aimAfter, target.position, target.radius);
}
void Session::tick(double seconds, Vec3 aimBefore, Vec3 aimAfter) {
  if (phase_ != Phase::Running || !std::isfinite(seconds) || seconds <= 0) return;
  const double end = std::min(duration_, stats_.elapsed + seconds);
  if (isTracking(mode_)) advanceTracking(end, seconds, aimBefore, aimAfter);
  stats_.elapsed = end;
  if (stats_.elapsed >= duration_) phase_ = Phase::Finished;
}
void Session::pause() {
  if (phase_ == Phase::Running) phase_ = Phase::Paused;
}
void Session::resume() {
  if (phase_ == Phase::Paused) phase_ = Phase::Running;
}
bool Session::shoot(Vec3 direction) {
  if (phase_ != Phase::Running || isTracking(mode_)) return false;
  ++stats_.shots;
  if (isSnake(mode_)) {
    const auto &tail = targets_.front();
    if (!rayHitsSphere({}, direction, tail.position, tail.radius)) return false;
    ++stats_.hits;
    snakeTail_ = (snakeTail_ + 1) % snakeCells_.size();
    const auto next = (snakeTail_ + snakeLength - 1) % snakeCells_.size();
    std::rotate(targets_.begin(), targets_.begin() + 1, targets_.end());
    targets_.back() = snakeTarget(snakeCells_[next]);
    return true;
  }
  for (auto &target : targets_) {
    if (rayHitsSphere({}, direction, target.position, target.radius)) {
      ++stats_.hits;
      target = spawn(target.cell);
      return true;
    }
  }
  return false;
}
bool appendRecord(const std::filesystem::path &path, const Record &r) {
  std::ofstream f(path, std::ios::app);
  f << recordModeId(r.mode) << ',';
  if (isTracking(r.mode)) {
    const auto &t = r.tracking;
    f << std::setprecision(12) << r.seconds << ',' << t.secondsOnTarget << ',' << t.longestStreak << ',' << t.turnSeconds << ',' << t.turnSecondsOnTarget;
  } else {
    f << r.hits << ',' << r.shots << ',' << std::setprecision(12) << r.seconds;
  }
  if (r.completedAt > 0) f << ',' << r.completedAt;
  f << '\n';
  f.close();
  return bool(f);
}
std::vector<Record> loadRecords(const std::filesystem::path &path) {
  std::vector<Record> result;
  std::ifstream f(path);
  std::string line;
  while (std::getline(f, line)) {
    std::replace(line.begin(), line.end(), ',', ' ');
    std::istringstream s(line);
    std::string mode;
    Record r{};
    if (!(s >> mode)) continue;
    constexpr std::array modes{Mode::Gridshot, Mode::Sixshot, Mode::GlideTrack, Mode::StrafeRecover, Mode::SmallSnake, Mode::LargeSnake};
    const auto match = std::find_if(modes.begin(), modes.end(), [&mode](Mode candidate) { return mode == recordModeId(candidate); });
    if (match == modes.end()) continue;
    r.mode = *match;
    if (isTracking(r.mode)) {
      auto &t = r.tracking;
      if (!(s >> r.seconds >> t.secondsOnTarget >> t.longestStreak >> t.turnSeconds >> t.turnSecondsOnTarget)) continue;
      const auto valid = [](double value, double maximum) { return std::isfinite(value) && value >= 0 && value <= maximum; };
      if (!std::isfinite(r.seconds) || r.seconds <= 0 || !valid(t.secondsOnTarget, r.seconds) || !valid(t.longestStreak, t.secondsOnTarget) ||
          !valid(t.turnSeconds, r.seconds) || !valid(t.turnSecondsOnTarget, std::min(t.turnSeconds, t.secondsOnTarget)))
        continue;
    } else {
      if (!(s >> r.hits >> r.shots >> r.seconds)) continue;
      if (r.hits < 0 || r.shots < r.hits || !std::isfinite(r.seconds) || r.seconds <= 0) continue;
    }
    std::int64_t timestamp = 0;
    if (s >> timestamp && timestamp > 0) r.completedAt = timestamp;
    result.push_back(r);
  }
  return result;
}
void RoundHistory::rebuildOrder() {
  leaderboard.resize(records.size());
  std::iota(leaderboard.begin(), leaderboard.end(), size_t{0});
  std::sort(leaderboard.begin(), leaderboard.end(), [&](size_t lhs, size_t rhs) {
    const auto &left = records[lhs], &right = records[rhs];
    if (left.score() != right.score()) return left.score() > right.score();
    if (left.completedAt != right.completedAt) return left.completedAt > right.completedAt;
    return lhs > rhs;
  });
  timeline.clear();
  for (size_t i = 0; i < records.size(); ++i)
    if (records[i].completedAt > 0) timeline.push_back(i);
  std::stable_sort(timeline.begin(), timeline.end(), [&](size_t lhs, size_t rhs) { return records[lhs].completedAt < records[rhs].completedAt; });
}
}  // namespace joy
