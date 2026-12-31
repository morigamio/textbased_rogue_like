#include "Bearings.h"

#include <algorithm>
#include <cstddef>
#include <cstdlib>
#include <vector>

#include "Routes.h"

namespace {

constexpr std::size_t lookAhead = 5;

std::string direction(Position from, const std::vector<Position>& route) {
    if (route.empty()) {
        return "";
    }
    const Position ahead = route[std::min(lookAhead, route.size()) - 1];
    const int x = ahead.x - from.x;
    const int y = ahead.y - from.y;
    if (std::abs(x) >= std::abs(y)) {
        return x > 0 ? "east" : "west";
    }
    return y > 0 ? "south" : "north";
}

std::string besidePath(const Level& level, Position position, Position step) {
    while (level.contains(position) && (level.at(position).role == Role::Path || level.at(position).role == Role::Waypoint)) {
        position = {position.x + step.x, position.y + step.y};
    }
    return level.contains(position) ? level.at(position).offPath : "";
}

}

std::map<std::string, Bearing> bearings(const Level& level, Position from, Position onward, Position back) {
    std::map<std::string, Bearing> result;
    const std::map<std::string, Position> steps = {{"north", {0, -1}}, {"east", {1, 0}}, {"south", {0, 1}}, {"west", {-1, 0}}};
    for (const auto& [name, step] : steps) {
        result[name] = {Way::Blocked, besidePath(level, from, step)};
    }
    const Routes routes(level, from);
    for (const auto& [goal, way] : {std::pair{back, Way::Back}, std::pair{onward, Way::Onward}}) {
        if (const std::string towards = direction(from, routes.path(goal)); !towards.empty()) {
            result[towards] = {way, ""};
        }
    }
    return result;
}
