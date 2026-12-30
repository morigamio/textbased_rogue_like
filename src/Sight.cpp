#include "Sight.h"

#include <algorithm>
#include <map>
#include <queue>

namespace {

constexpr std::size_t maxTargets = 6;
constexpr Position directions[] = {{1, 0}, {-1, 0}, {0, 1}, {0, -1}};

struct Kind {
    std::string_view name;
    std::string_view description;
    bool concealed = false;
};

const std::map<char, Kind> kinds = {
    {'P', {"the Alchemist's hut", "Smoke curls from the chimney. Jars glint behind the window."}},
    {'A', {"the Armorsmith", "Dented helmets hang by the door like trophies."}},
    {'W', {"the Weaponsmith", "The ring of a hammer on steel. The air smells of coal."}},
    {'T', {"the Teacher's house", "Stacks of books lean against the window from inside."}},
    {'F', {"the food stall", "Fresh bread and a wheel of cheese. Your stomach growls."}},
    {'0', {"a chest", "An old chest, its lid slightly open.", true}},
    {'=', {"a narrow wooden bridge", "The planks are old and wet. Rusty nails stick out of the railing."}},
    {'<', {"stairs leading up", "Worn stone steps climb into the dark."}},
    {'>', {"stairs leading down", "Cold air rises from below."}},
    {'O', {"a trapdoor", "A wooden hatch in the ground, bolted shut.", true}},
    {'d', {"a stray dog", "Thin, muddy and friendly. It wags its tail at you."}},
};

struct Area {
    std::string_view name;
    std::string_view farAway;
    std::string_view description;
    std::string_view scene;
    Position waypoint;
    int fromX;
    int toX;
};

constexpr Area areas[] = {
    {"Eastbrook", "the village to the west", "Chimneys smoke above low roofs. Someone is baking bread.",
     "A sunlit meadow at the edge of the village.", {22, 9}, 0, 40},
    {"The forest edge", "a dark forest to the east", "Tall pines, close together. Birds fall silent when you look.",
     "Tall grass and the first trees. The air is cooler here.", {62, 10}, 40, 1000},
};

const Area& areaOf(Position where) {
    for (const Area& area : areas) {
        if (where.x >= area.fromX && where.x < area.toX) {
            return area;
        }
    }
    return areas[0];
}

}

Routes::Routes(const Level& level, Position from, const std::vector<Entity>& blockers)
    : width(level.width()), height(level.height()), distance(width * height, -1), previous(width * height, -1) {
    auto blocked = [&](Position position) {
        return std::any_of(blockers.begin(), blockers.end(), [&](const Entity& e) { return e.position == position; });
    };
    std::queue<Position> open;
    distance[index(from)] = 0;
    open.push(from);
    while (!open.empty()) {
        Position current = open.front();
        open.pop();
        for (Position direction : directions) {
            Position next{current.x + direction.x, current.y + direction.y};
            if (!level.walkable(next.x, next.y) || blocked(next) || distance[index(next)] >= 0) {
                continue;
            }
            distance[index(next)] = distance[index(current)] + 1;
            previous[index(next)] = index(current);
            open.push(next);
        }
    }
}

std::optional<int> Routes::steps(Position to) const {
    if (!contains(to) || distance[index(to)] < 0) {
        return std::nullopt;
    }
    return distance[index(to)];
}

std::vector<Position> Routes::path(Position to) const {
    std::vector<Position> result;
    for (int i = index(to); previous[i] >= 0; i = previous[i]) {
        result.push_back({i % width, i / width});
    }
    std::reverse(result.begin(), result.end());
    return result;
}

bool Routes::contains(Position position) const {
    return position.x >= 0 && position.y >= 0 && position.x < width && position.y < height;
}

std::vector<Target> visibleTargets(const Level& level, const Routes& routes, const std::vector<Entity>& entities,
                                   const std::vector<bool>& discovered, Position player, Position corner, int viewWidth,
                                   int viewHeight) {
    std::vector<Target> targets;
    auto consider = [&](std::optional<Target>& best, const Kind& kind, Position anchor, Position goal) {
        if (auto steps = routes.steps(goal); steps && (!best || *steps < best->steps)) {
            best = Target{kind.name, kind.description, anchor, goal, *steps};
        }
    };
    auto inLevel = [&](Position p) { return p.x >= 0 && p.y >= 0 && p.x < level.width() && p.y < level.height(); };
    auto inView = [&](Position p) {
        return p.x >= corner.x && p.y >= corner.y && p.x < corner.x + viewWidth && p.y < corner.y + viewHeight;
    };

    std::vector<bool> seen(level.width() * level.height());
    for (int y = corner.y; y < corner.y + viewHeight; ++y) {
        for (int x = corner.x; x < corner.x + viewWidth; ++x) {
            char glyph = level.glyph(x, y);
            auto kind = kinds.find(glyph);
            if (kind == kinds.end() || seen[y * level.width() + x] ||
                (kind->second.concealed && !discovered[y * level.width() + x])) {
                continue;
            }
            std::optional<Target> best;
            std::vector<Position> todo{{x, y}};
            seen[y * level.width() + x] = true;
            while (!todo.empty()) {
                Position cell = todo.back();
                todo.pop_back();
                consider(best, kind->second, {x, y}, cell);
                for (Position direction : directions) {
                    Position next{cell.x + direction.x, cell.y + direction.y};
                    if (inLevel(next) && !seen[next.y * level.width() + next.x] && level.glyph(next.x, next.y) == glyph) {
                        seen[next.y * level.width() + next.x] = true;
                        todo.push_back(next);
                    }
                }
            }
            if (best) {
                targets.push_back(*best);
            }
        }
    }

    for (const Entity& entity : entities) {
        auto kind = kinds.find(entity.glyph);
        if (kind == kinds.end() || !inView(entity.position)) {
            continue;
        }
        std::optional<Target> best;
        for (Position direction : directions) {
            consider(best, kind->second, entity.position, {entity.position.x + direction.x, entity.position.y + direction.y});
        }
        if (best) {
            targets.push_back(*best);
        }
    }

    std::stable_sort(targets.begin(), targets.end(), [](const Target& a, const Target& b) { return a.steps < b.steps; });
    if (targets.size() > maxTargets) {
        targets.resize(maxTargets);
    }
    const Area& here = areaOf(player);
    for (const Area& area : areas) {
        if (&area == &here) {
            continue;
        }
        if (auto steps = routes.steps(area.waypoint)) {
            targets.push_back({area.farAway, area.description, area.waypoint, area.waypoint, *steps});
        }
    }
    return targets;
}

std::string sceneAt(char tile, Position where) {
    if (tile == '.') {
        return std::string(areaOf(where).scene);
    }
    if (tile == '=') {
        return "You stand on a narrow wooden bridge. The river rushes below.";
    }
    if (auto kind = kinds.find(tile); kind != kinds.end()) {
        return "You are at " + std::string(kind->second.name) + ".";
    }
    return "You look around.";
}

std::string_view areaAt(Position where) {
    return areaOf(where).name;
}

bool concealed(char glyph) {
    auto kind = kinds.find(glyph);
    return kind != kinds.end() && kind->second.concealed;
}

std::string_view nameOf(char glyph) {
    return kinds.at(glyph).name;
}
