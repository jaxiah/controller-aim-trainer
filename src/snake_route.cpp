#include "snake_route.h"

#include <algorithm>
#include <array>
#include <stdexcept>

namespace joy {
namespace {
constexpr int maxRepeatLength = 32;
constexpr std::array<SnakeCell, snakeLength> sharedBody{36, 27, 18, 9, 10, 1, 2, 3};

// Each continuation visits distinct cells after the shared body and closes back at
// its tail. All fragments can therefore be joined at the same ordered snake state.
constexpr auto fragment0 =
    std::to_array<SnakeCell>({11, 12, 22, 13, 23, 33, 34, 24, 14, 6, 7, 8, 16, 15, 25, 17, 26, 35, 43, 42, 41, 40, 30, 20, 19, 29, 39, 38, 37});
constexpr auto fragment1 = std::to_array<SnakeCell>({13, 22, 23, 24, 25, 15, 5, 6, 7, 16, 26, 34, 42, 33, 32, 41, 31, 21, 11, 20, 30, 40, 39, 29, 19, 28});
constexpr auto fragment2 = std::to_array<SnakeCell>({4, 5, 13, 12, 22, 14, 15, 16, 25, 33, 34, 35, 44, 43, 42, 32, 31, 41, 40, 39, 30, 21, 11, 20, 29, 38, 37});
constexpr auto fragment3 = std::to_array<SnakeCell>({12, 22, 31, 23, 15, 16, 6, 7, 8, 17, 26, 25, 34, 43, 33, 24, 32, 40, 39, 38, 29, 20, 11, 19, 28, 37});
constexpr auto fragment4 = std::to_array<SnakeCell>({12, 22, 13, 5, 15, 25, 34, 26, 35, 44, 43, 42, 33, 24, 14, 23, 32, 41, 31, 21, 30, 39, 29, 20, 28});
constexpr auto fragment5 = std::to_array<SnakeCell>({13, 22, 23, 24, 25, 15, 5, 6, 7, 16, 26, 34, 42, 41, 40, 32, 31, 39, 30, 21, 12, 20, 28, 29, 37});
constexpr auto fragment6 = std::to_array<SnakeCell>({4, 5, 13, 12, 22, 14, 15, 16, 25, 33, 43, 42, 41, 40, 32, 24, 23, 31, 39, 30, 21, 20, 19, 29, 38, 37});
constexpr auto fragment7 = std::to_array<SnakeCell>({11, 12, 22, 13, 23, 33, 34, 24, 14, 6, 7, 8, 17, 16, 15, 25, 35, 44, 43, 42, 32, 31, 30, 29, 20, 28});
constexpr auto fragment8 = std::to_array<SnakeCell>({13, 22, 23, 24, 25, 15, 5, 6, 7, 16, 26, 34, 42, 33, 41, 32, 31, 30, 20, 12, 11, 19, 29, 39, 38, 37});
constexpr auto marker = std::to_array<SnakeCell>({12, 22, 13, 5, 15, 25, 34, 26, 35, 44, 43, 42, 41, 33, 24, 32, 40, 39, 31, 21, 11, 20, 29, 38, 37});
constexpr std::array<std::span<const SnakeCell>, 9> continuations{fragment0, fragment1, fragment2, fragment3, fragment4,
                                                                  fragment5, fragment6, fragment7, fragment8};

size_t sample(std::mt19937 &random, size_t count) { return std::uniform_int_distribution<size_t>(0, count - 1)(random); }

struct Step {
  int x, y;
  bool operator==(const Step &) const = default;
};

Step stepBetween(SnakeCell start, SnakeCell end) { return {end % snakeColumns - start % snakeColumns, end / snakeColumns - start / snakeColumns}; }

std::vector<SnakeCell> stitchRoute(std::mt19937 &random, size_t minimum, bool fallback) {
  const size_t regularCount = continuations.size();
  const size_t markerLength = sharedBody.size() + marker.size();
  std::vector<SnakeCell> cells;
  cells.reserve(minimum + snakeColumns * snakeRows);
  const auto append = [&cells](std::span<const SnakeCell> continuation) {
    cells.insert(cells.end(), sharedBody.begin(), sharedBody.end());
    cells.insert(cells.end(), continuation.begin(), continuation.end());
  };

  constexpr std::array fallbackStrides{1u, 2u, 4u, 5u, 7u, 8u};  // Coprime with the nine regular fragments.
  const size_t stride = fallbackStrides[sample(random, fallbackStrides.size())];
  size_t fragment = sample(random, regularCount);
  while (cells.size() + markerLength < minimum) {
    append(continuations[fragment]);
    const size_t advance = fallback ? stride : 1 + sample(random, regularCount - 1);
    fragment = (fragment + advance) % regularCount;
  }
  // The shared body occurs only at the fragment boundaries. This unique fragment
  // gives the resulting cell sequence a single full-length period.
  append(marker);

  const bool mirrorX = sample(random, 2) != 0;
  const bool mirrorY = sample(random, 2) != 0;
  for (auto &cell : cells) {
    const int x = cell % snakeColumns, y = cell / snakeColumns;
    cell = static_cast<SnakeCell>((mirrorY ? snakeRows - 1 - y : y) * snakeColumns + (mirrorX ? snakeColumns - 1 - x : x));
  }
  std::rotate(cells.begin(), cells.begin() + sample(random, cells.size()), cells.end());
  return cells;
}
}  // namespace

bool SnakeRouteQuality::meetsLimits(size_t steps) const {
  const auto turns = static_cast<size_t>(leftTurns + rightTurns);
  return legal && diagonalSteps > 0 && !repeatedLoop && 100 * turns >= 25 * steps && 100 * turns <= 65 * steps && 5 * static_cast<size_t>(leftTurns) >= turns &&
         5 * static_cast<size_t>(rightTurns) >= turns && longestStraight <= 4 && longestTurning <= 5;
}

SnakeRouteQuality inspectSnakeRoute(std::span<const SnakeCell> cells) {
  SnakeRouteQuality result;
  if (cells.size() < snakeLength) return result;
  // An extended view makes the same checks cover the seam and the interior.
  std::vector<SnakeCell> ring(cells.begin(), cells.end());
  ring.reserve(cells.size() + 2 * maxRepeatLength);
  for (int i = 0; i < 2 * maxRepeatLength; ++i) ring.push_back(cells[i % cells.size()]);

  std::uint64_t occupied = 0;
  for (size_t i = 0; i < cells.size() + snakeLength - 1; ++i) {
    const auto cell = ring[i];
    const auto step = stepBetween(cell, ring[i + 1]);
    if (cell >= snakeColumns * snakeRows || std::max(std::abs(step.x), std::abs(step.y)) != 1) return result;
    if (i >= snakeLength) occupied &= ~(std::uint64_t{1} << ring[i - snakeLength]);
    const auto bit = std::uint64_t{1} << cell;
    if (occupied & bit) return result;
    occupied |= bit;
    if (step.x != 0 && step.y != 0 && i < cells.size()) {
      ++result.diagonalSteps;
      // The opposite diagonal of this grid square is the only segment that can cross this one.
      const int otherX = cell + step.x, otherY = cell + step.y * snakeColumns;
      for (int gap = 2; gap < snakeLength - 1; ++gap) {
        const auto a = ring[i + gap], b = ring[i + gap + 1];
        if ((a == otherX && b == otherY) || (a == otherY && b == otherX)) return result;
      }
    }
  }
  result.legal = true;

  auto previous = stepBetween(cells.back(), cells.front());
  int straight = 0, turning = 0;
  for (size_t i = 0; i < cells.size() + 6; ++i) {
    const auto direction = stepBetween(ring[i], ring[i + 1]);
    if (direction == previous) {
      ++straight;
      turning = 0;
    } else {
      straight = 1;
      ++turning;
      if (i < cells.size()) {
        if (previous.x * direction.y - previous.y * direction.x < 0)
          ++result.rightTurns;
        else
          ++result.leftTurns;
      }
    }
    result.longestStraight = std::max(result.longestStraight, straight);
    result.longestTurning = std::max(result.longestTurning, turning);
    previous = direction;
  }

  for (size_t i = 0; i < cells.size(); ++i) {
    const auto from = ring.begin() + i;
    for (int length = 9; length <= maxRepeatLength; ++length) {
      if (*from != from[length]) continue;
      const auto firstMismatch = std::mismatch(from, from + length, from + length).first;
      const auto equal = static_cast<int>(firstMismatch - from);
      if (equal == length) result.repeatedLoop = true;
      result.repeatedCellSteps += equal;
    }
  }
  return result;
}

SnakeRoute buildSnakeRoute(std::mt19937 &random, int seconds, bool forceFallback) {
  const size_t minimum = std::clamp(seconds, 15, 300) * snakeStepsPerSecond;
  constexpr int attempts = 3;
  SnakeRoute best;
  double bestRepetition = 0;
  for (int i = 0; !forceFallback && i < attempts; ++i) {
    auto candidate = stitchRoute(random, minimum, false);
    const auto quality = inspectSnakeRoute(candidate);
    if (candidate.size() < minimum || !quality.meetsLimits(candidate.size())) continue;
    const double repetition = static_cast<double>(quality.repeatedCellSteps) / candidate.size();
    if (best.cells.empty() || repetition < bestRepetition) {
      best.cells = std::move(candidate);
      bestRepetition = repetition;
    }
  }
  if (!best.cells.empty()) return best;

  auto fallback = stitchRoute(random, minimum, true);
  if (fallback.size() < minimum || !inspectSnakeRoute(fallback).meetsLimits(fallback.size())) throw std::logic_error("Invalid Snake fallback route");
  return {std::move(fallback), true};
}
}  // namespace joy
