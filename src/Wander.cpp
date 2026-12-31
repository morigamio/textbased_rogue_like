#include "Wander.h"

#include <algorithm>
#include <cstdlib>

void wander(const Level& level, std::vector<Entity>& entities, Position player, std::mt19937& random) {
    constexpr Position directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};
    for (Entity& entity : entities) {
        std::vector<Position> choices{entity.position};
        for (Position direction : directions) {
            Position next{entity.position.x + direction.x, entity.position.y + direction.y};
            bool nearHome = std::abs(next.x - entity.home.x) <= wanderRange && std::abs(next.y - entity.home.y) <= wanderRange;
            bool taken = next == player || std::any_of(entities.begin(), entities.end(), [&](const Entity& e) { return e.position == next; });
            if (nearHome && !taken && level.walkable(next)) {
                choices.push_back(next);
            }
        }
        entity.position = choices[std::uniform_int_distribution<std::size_t>(0, choices.size() - 1)(random)];
    }
}
