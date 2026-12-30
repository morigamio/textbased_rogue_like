#pragma once

#include <cstddef>
#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "Level.h"

class Routes {
public:
    Routes(const Level& level, Position from, const std::vector<Entity>& blockers);

    std::optional<int> steps(Position to) const;
    std::vector<Position> path(Position to) const;

private:
    int width;
    int height;
    std::vector<int> distance;
    std::vector<int> previous;

    bool contains(Position position) const;
    int index(Position position) const { return position.y * width + position.x; }
};

struct Target {
    std::string_view name;
    std::string_view description;
    Position anchor;
    Position goal;
    int steps;
};

inline constexpr int discoveryRange = 4;

struct Sight {
    std::string_view area;
    std::string scene;
    std::string note;
    std::vector<Target> targets;
    std::optional<std::size_t> selected;
};

std::vector<Target> visibleTargets(const Level& level, const Routes& routes, const std::vector<Entity>& entities,
                                   const std::vector<bool>& discovered, Position player, Position corner, int viewWidth,
                                   int viewHeight);
std::string sceneAt(char tile, Position where);
std::string_view areaAt(Position where);
bool concealed(char glyph);
std::string_view nameOf(char glyph);
