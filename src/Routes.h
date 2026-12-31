#pragma once

#include <vector>

#include "Level.h"

class Routes {
public:
    Routes(const Level& level, Position from);

    std::vector<Position> path(Position to) const;

private:
    int width;
    int height;
    std::vector<int> distance;
    std::vector<int> previous;

    int index(Position position) const { return position.y * width + position.x; }
};
