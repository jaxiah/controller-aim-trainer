#pragma once

#include <cstddef>
#include <cstdint>
#include <random>
#include <span>
#include <vector>

namespace joy {
inline constexpr int snakeColumns = 9, snakeRows = 5, snakeLength = 8;
inline constexpr int snakeStepsPerSecond = 20;
using SnakeCell = std::uint8_t;

struct SnakeRoute {
  std::vector<SnakeCell> cells;
  bool usedFallback{};
};

struct SnakeRouteQuality {
  bool legal{};
  int diagonalSteps{}, leftTurns{}, rightTurns{}, longestStraight{}, longestTurning{}, repeatedCellSteps{};
  bool repeatedLoop{};
  bool meetsLimits(std::size_t steps) const;
};

SnakeRouteQuality inspectSnakeRoute(std::span<const SnakeCell> cells);
SnakeRoute buildSnakeRoute(std::mt19937 &random, int seconds, bool forceFallback = false);
}  // namespace joy
