#pragma once
#include <array>
#include <cmath>
#include <cstdint>
#include <filesystem>
#include <optional>
#include <random>
#include <string>
#include <vector>

#include "snake_route.h"

namespace joy {
constexpr float pi = 3.14159265358979323846f;
constexpr float radians(float degrees) { return degrees * pi / 180.0f; }
struct Vec2 {
  float x{}, y{};
};
struct Vec3 {
  float x{}, y{}, z{};
  Vec3 operator+(Vec3 b) const { return {x + b.x, y + b.y, z + b.z}; }
  Vec3 operator-(Vec3 b) const { return {x - b.x, y - b.y, z - b.z}; }
  Vec3 operator*(float s) const { return {x * s, y * s, z * s}; }
};
inline float dot(Vec3 a, Vec3 b) { return a.x * b.x + a.y * b.y + a.z * b.z; }
inline Vec3 normalized(Vec3 v) {
  const float n = std::sqrt(dot(v, v));
  return n > 0 ? v * (1 / n) : Vec3{};
}
Vec2 linearStick(Vec2 raw, float deadzone);
enum class ResponseCurve { Linear, SlowStart, QuickStart, S, ReverseS, Count };
const char *curveName(ResponseCurve curve);
// Maps effective radius [0,1] to speed ratio [0,1], without time-dependent
// state.
float curveValue(float magnitude, ResponseCurve curve, float strength);
Vec2 responseStick(Vec2 raw, float deadzone, ResponseCurve curve, float strength);
// Per-frame mean signed yaw/pitch rates, in degrees per second.
Vec2 angularVelocity(Vec2 appliedDegrees, double seconds);
class TriggerLatch {
 public:
  bool update(float value) {
    if (value <= 0.25f) held_ = false;
    if (value >= 0.30f && !held_) {
      held_ = true;
      return true;
    }
    return false;
  }

 private:
  bool held_ = false;
};
struct Camera {
  float yaw{}, pitch{};
  Vec3 forward() const;
  Vec3 right() const;
  Vec3 up() const;
  // Both rotation paths return actual applied yaw/pitch displacement in
  // degrees. Measure yaw before wrapping, and pitch after applying its limits.
  Vec2 rotateDegrees(Vec2 degrees);
  Vec2 turn(Vec2 input, float horizontalSpeed, float verticalSpeed, float seconds, bool invertY = false);
};
enum class Crosshair { Original, SmallCross, Dot, Count };
const char *crosshairName(Crosshair style);
struct Config {
  float horizontalSpeed = 300, verticalSpeed = 300, deadzone = 0.10f, fov = 100, targetScale = 1, volume = 0.35f;
  int duration = 60;
  bool invertY = false, vsync = true;
  ResponseCurve curve = ResponseCurve::Linear;
  float curveStrength = 0.5f;
  int resolutionWidth = 1920, resolutionHeight = 1080;
  bool fullscreen = false;
  Crosshair crosshair = Crosshair::Original;
  int mouseCpi = 400;
  float mouseCmPer360 = 40.0f;
  float mouseDegreesPerCount() const;
  void sanitize();
};
Config loadConfig(const std::filesystem::path &path);
bool saveConfig(const std::filesystem::path &path, const Config &config);
enum class Mode { Gridshot, Sixshot, GlideTrack, StrafeRecover, SmallSnake, LargeSnake, Count };
const char *modeName(Mode mode);
constexpr bool isTracking(Mode mode) { return mode == Mode::GlideTrack || mode == Mode::StrafeRecover; }
constexpr bool isSnake(Mode mode) { return mode == Mode::SmallSnake || mode == Mode::LargeSnake; }
enum class Phase { Ready, Running, Paused, Finished };
struct Target {
  Vec3 position;
  float radius;
  int cell;
};
bool rayHitsSphere(Vec3 origin, Vec3 direction, Vec3 center, float radius);
struct TrackingStats {
  double secondsOnTarget{}, longestStreak{}, turnSeconds{}, turnSecondsOnTarget{};
  double rate(double elapsed) const { return elapsed > 0 ? 100 * secondsOnTarget / elapsed : 0; }
  double turnRate() const { return turnSeconds > 0 ? 100 * turnSecondsOnTarget / turnSeconds : 0; }
};
struct Stats {
  int shots{}, hits{};
  double elapsed{};
  TrackingStats tracking;
  double trackingRate() const { return tracking.rate(elapsed); }
  double accuracy() const { return shots ? 100.0 * hits / shots : 0; }
};
inline std::optional<double> millisecondsPerHit(double elapsed, int hits) {
  if (elapsed <= 0 || hits <= 0) return std::nullopt;
  return 1000.0 * elapsed / hits;
}
class Session {
 public:
  explicit Session(unsigned seed = std::random_device{}()) : random_(seed) {}
  void reset(Mode mode, const Config &config);
  void start();
  void tick(double seconds, Vec3 aimBefore = {}, Vec3 aimAfter = {});
  void pause();
  void resume();
  bool shoot(Vec3 direction);
  Phase phase() const { return phase_; }
  Mode mode() const { return mode_; }
  const std::vector<Target> &targets() const { return targets_; }
  const Stats &stats() const { return stats_; }
  bool onTarget() const { return onTarget_; }
  double remaining() const { return duration_ - stats_.elapsed; }

 private:
  Target spawn(int previous = -1);
  Target snakeTarget(SnakeCell cell) const;
  void nextTrackingLeg(double start, double yaw, int direction);
  Vec3 trackingPosition(double time) const;
  void advanceTracking(double end, double frameSeconds, Vec3 aimBefore, Vec3 aimAfter);
  struct TrackingLeg {
    double start{}, from{}, to{}, duration{}, ramp{};
    int direction{1};
    double end() const { return start + duration; }
  } leg_;
  double pitchPeriod_{}, streak_{};
  bool onTarget_{};
  std::mt19937 random_;
  std::vector<Target> targets_;
  std::vector<SnakeCell> snakeCells_;
  size_t snakeTail_{};
  Phase phase_ = Phase::Ready;
  Mode mode_ = Mode::Gridshot;
  Stats stats_;
  double duration_ = 60;
  float scale_ = 1;
};
struct Record {
  Mode mode;
  int hits{}, shots{};
  double seconds{};
  TrackingStats tracking;
  std::int64_t completedAt{};
  double score() const { return isTracking(mode) ? tracking.rate(seconds) : hits; }
};
struct RoundHistory {
  std::vector<Record> records;
  std::vector<size_t> leaderboard, timeline;
  void rebuildOrder();
};
bool appendRecord(const std::filesystem::path &path, const Record &record);
std::vector<Record> loadRecords(const std::filesystem::path &path);
}  // namespace joy
