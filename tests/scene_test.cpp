#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <random>
#include <set>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "../src/Bearings.h"
#include "../src/Hud.h"
#include "../src/Level.h"
#include "../src/Routes.h"
#include "../src/Scene.h"
#include "../src/Wander.h"

int main() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        if (!ok) {
            std::cerr << "FAILED: " << what << '\n';
            ++failures;
        }
    };
    const std::filesystem::path adventure = std::filesystem::path(ADVENTURES_DIR) / "first_campaign";
    for (const std::string name : {"level1", "level2"}) {
        const Level level = loadLevel(adventure, name);
        const Position corner = Hud::camera(level, level.player().position);
        const Position player = level.player().position;
        check(player.x >= corner.x && player.x < corner.x + Hud::mapWidth && player.y >= corner.y && player.y < corner.y + Hud::mapHeight,
              name + " shows the hero");
        check(level.height() >= Hud::mapHeight || corner.y == (level.height() - Hud::mapHeight) / 2, name + " is centred if it is small");
    }

    const std::filesystem::path broken = std::filesystem::temp_directory_path() / "scene_test";
    std::filesystem::create_directories(broken / "scenes");
    std::filesystem::copy_file(adventure / "scenes" / "level1.png", broken / "scenes" / "level1.png", std::filesystem::copy_options::overwrite_existing);
    std::ofstream(broken / "legend.json") << "{}";
    bool rejected = false;
    try {
        loadLevel(broken, "level1");
    } catch (const std::runtime_error&) {
        rejected = true;
    }
    std::filesystem::remove_all(broken);
    check(rejected, "a colour missing from the legend is rejected");

    const Kind meadow{".", Color(7), "", "", true, false, Role::Ground};
    const Kind trail{"=", Color(7), "", "", true, false, Role::Path};
    const Kind stop{":", Color(7), "", "", true, true, Role::Waypoint};
    const Kind hero{"@", Color(7), "", "", false, false, Role::Start};
    const Level detour(3, {meadow, hero, trail, stop}, {1, 0, 3, 2, 0, 2, 2, 2, 2});
    check(Routes(detour, {0, 0}).path({2, 0}).size() == 6, "the hero follows the path, even if the meadow is shorter");
    check(Routes(detour, {2, 0}).path({0, 0}).size() == 6, "the start lies on the path");
    check(Routes(Level(3, {meadow, hero, trail, stop}, {1, 0, 3}), {0, 0}).path({2, 0}).empty(), "there is no walk without a path");
    const Level row(5, {meadow, hero, trail, stop}, {1, 2, 3, 2, 3});
    check(Routes(row, {0, 0}).path({2, 0}).size() == 2 && Routes(row, {0, 0}).path({4, 0}).empty(), "a path ends at the next waypoint");

    Kind bush{"*", Color(7)};
    bush.offPath = "bushes";
    const Level bend(4, {meadow, hero, trail, stop, bush}, {1, 0, 0, 0, 2, 0, 0, 0, 2, 0, 0, 0, 2, 2, 2, 3, 4, 0, 0, 0});
    std::map<std::string, Bearing> around = bearings(bend, {0, 3}, {3, 3}, {0, 0});
    check(around["east"].way == Way::Onward && around["north"].way == Way::Back, "directions follow the painted path");
    check(around["south"].way == Way::Blocked && around["south"].text == "bushes" && around["west"].text.empty(), "beside the path lies what is painted there");

    const Kind ground{".", Color(7), "", "", true, false, Role::Ground};
    const Kind wall{"#", Color(7)};
    const Kind start{"@", Color(7), "", "", false, false, Role::Start};
    const Kind dog{"d", Color(7), "a dog", "", false, false, Role::Wanderer};
    const Level yard(5, {ground, wall, start, dog}, {0, 0, 0, 0, 0,
                                                             0, 0, 1, 0, 0,
                                                             0, 0, 3, 2, 0,
                                                             0, 0, 0, 0, 0,
                                                             0, 0, 0, 0, 0});
    std::vector<Entity> dogs = yard.inhabitants();
    check(dogs.size() == 1 && yard.at({2, 2}).role == Role::Ground, "a drawn dog lives on the ground");
    std::mt19937 random(1);
    std::set<std::pair<int, int>> steppedOn;
    for (int i = 0; i < 2000; ++i) {
        Position before = dogs[0].position;
        wander(yard, dogs, yard.player().position, random);
        Position after = dogs[0].position;
        check(std::abs(after.x - before.x) + std::abs(after.y - before.y) <= 1, "a dog moves at most one cell per turn");
        steppedOn.insert({after.x, after.y});
    }
    check(steppedOn == std::set<std::pair<int, int>>{{1, 1}, {1, 2}, {1, 3}, {2, 2}, {2, 3}, {3, 3}},
          "a dog roams the 3x3 cells around its start, except walls, the player and what they cut off");
    return failures;
}
