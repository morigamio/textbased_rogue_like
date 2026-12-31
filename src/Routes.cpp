#include "Routes.h"

#include <algorithm>
#include <queue>

namespace {

bool onPath(const Level& level, Position position) {
    if (!level.contains(position)) {
        return false;
    }
    const Role role = level.at(position).role;
    return role == Role::Path || role == Role::Waypoint || position == level.player().position;
}

}

Routes::Routes(const Level& level, Position from)
    : width(level.width()), height(level.height()), distance(width * height, -1), previous(width * height, -1) {
    constexpr Position directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    std::queue<Position> open;
    distance[index(from)] = 0;
    open.push(from);
    while (!open.empty()) {
        Position current = open.front();
        open.pop();
        if (current != from && level.at(current).role == Role::Waypoint) {
            continue;
        }
        for (Position direction : directions) {
            Position next{current.x + direction.x, current.y + direction.y};
            if (!onPath(level, next) || distance[index(next)] >= 0) {
                continue;
            }
            distance[index(next)] = distance[index(current)] + 1;
            previous[index(next)] = index(current);
            open.push(next);
        }
    }
}

std::vector<Position> Routes::path(Position to) const {
    std::vector<Position> result;
    for (int i = index(to); previous[i] >= 0; i = previous[i]) {
        result.push_back({i % width, i / width});
    }
    std::reverse(result.begin(), result.end());
    return result;
}
