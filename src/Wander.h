#pragma once

#include <random>
#include <vector>

#include "Level.h"

inline constexpr int wanderRange = 1;

void wander(const Level& level, std::vector<Entity>& entities, Position player, std::mt19937& random);
