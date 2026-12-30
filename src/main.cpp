#include <conio.h>

#include <cctype>
#include <chrono>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

#include "Hud.h"
#include "Inventory.h"
#include "Level.h"
#include "Sight.h"
#include "Terminal.h"

class Game {
public:
    Game() {
        if (level.width() < Hud::mapWidth || level.height() < Hud::mapHeight) {
            throw std::logic_error("level is smaller than the map view");
        }
        look();
    }

    void run() {
        render();
        while (running) {
            int key = std::tolower(_getch());
            if (!hud.handle(key)) {
                act(key);
            }
            render();
        }
    }

private:
    static constexpr int escape = 27;
    static constexpr auto stepDelay = std::chrono::milliseconds(70);

    Level level;
    Screen screen{Hud::width, Hud::height};
    Hud hud;
    Entity player{level.playerPosition(), '@', 229};
    Inventory inventory;
    std::vector<Entity> entities{{{24, 8}, 'd', 180}};
    std::vector<std::string> log{"You arrive in Eastbrook."};
    std::vector<bool> discovered = std::vector<bool>(level.width() * level.height());
    Sight sight;
    int turn = 0;
    bool running = true;

    void act(int key) {
        if (key == escape) {
            if (sight.selected) {
                sight.selected.reset();
            } else {
                running = false;
            }
            return;
        }
        if (key >= '1' && key <= '9') {
            std::size_t index = key - '1';
            if (index < sight.targets.size()) {
                sight.selected = index;
            }
            return;
        }
        if (!sight.selected) {
            if (key == 'l') {
                lookAround();
            }
            return;
        }
        Target target = sight.targets[*sight.selected];
        if (key == 'l') {
            sight.note = target.description;
            spend(1, "You look at " + std::string(target.name) + ".");
        } else if (key == 's' && target.steps > 0) {
            walk(target, 1);
        } else if (key == 'g' && target.steps > 0) {
            walk(target, target.steps);
        }
    }

    void lookAround() {
        sight.note = "You take your time and look around. " + std::to_string(sight.targets.size()) + " things catch your eye.";
        spend(1, "You look around.");
    }

    void spend(int turns, const std::string& entry) {
        turn += turns;
        log.push_back(entry + "  " + std::to_string(turns) + (turns == 1 ? " turn" : " turns"));
    }

    void walk(const Target& target, int steps) {
        Routes routes(level, player.position, entities);
        std::vector<Position> path = routes.path(target.goal);
        std::string name(target.name);
        sight.note.clear();
        std::size_t entry = log.size();
        log.emplace_back();
        int taken = 0;
        bool interrupted = false;
        while (taken < steps && taken < static_cast<int>(path.size()) && !interrupted) {
            player.position = path[taken++];
            ++turn;
            log[entry] = "You walk toward " + name + ".  " + std::to_string(taken) + (taken == 1 ? " turn" : " turns");
            interrupted = discover();
            render();
            std::this_thread::sleep_for(stepDelay);
        }
    }

    bool discover() {
        bool found = false;
        for (int y = player.position.y - discoveryRange; y <= player.position.y + discoveryRange; ++y) {
            for (int x = player.position.x - discoveryRange; x <= player.position.x + discoveryRange; ++x) {
                if (x < 0 || y < 0 || x >= level.width() || y >= level.height()) {
                    continue;
                }
                std::size_t index = y * level.width() + x;
                if (concealed(level.glyph(x, y)) && !discovered[index]) {
                    discovered[index] = true;
                    log.push_back("You notice " + std::string(nameOf(level.glyph(x, y))) + ". You stop.");
                    found = true;
                }
            }
        }
        return found;
    }

    void look() {
        Routes routes(level, player.position, entities);
        std::optional<Position> chosen;
        if (sight.selected) {
            chosen = sight.targets[*sight.selected].anchor;
        }
        sight.area = areaAt(player.position);
        sight.scene = sceneAt(level.glyph(player.position.x, player.position.y), player.position);
        sight.targets = visibleTargets(level, routes, entities, discovered, player.position, Hud::camera(level, player.position),
                                       Hud::mapWidth, Hud::mapHeight);
        sight.selected.reset();
        for (std::size_t i = 0; i < sight.targets.size(); ++i) {
            if (chosen == sight.targets[i].anchor) {
                sight.selected = i;
            }
        }
    }

    void render() {
        look();
        hud.draw(screen, {level, player, entities, discovered, sight, log, turn});
        screen.present();
    }
};

int main() {
    Console console(Hud::width, Hud::height);
    Game().run();
}
