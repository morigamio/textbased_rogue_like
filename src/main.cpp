#include <conio.h>

#include <algorithm>
#include <cctype>
#include <chrono>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <optional>
#include <random>
#include <stdexcept>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "Bearings.h"
#include "Check.h"
#include "Hud.h"
#include "Level.h"
#include "Routes.h"
#include "Scene.h"
#include "Story.h"
#include "StoryFile.h"
#include "Terminal.h"
#include "Wander.h"

class Game {
public:
    Game(const std::filesystem::path& adventure, const std::filesystem::path& character)
        : story(loadStory(adventure, loadCharacter(character))), level(loadLevel(adventure, story.scene())) {
        const std::vector<std::string> problems = misplacedPlaces(story, level);
        if (!problems.empty()) {
            throw std::runtime_error(problems.front());
        }
    }

    void run() {
        render();
        while (running) {
            int key = _getch();
            if (key == 0 || key == extendedKey) {
                scroll(_getch());
                render();
                continue;
            }
            if (!shownItem.empty()) {
                decide(key);
            } else if (hud.menuOpen()) {
                hud.handle(std::tolower(key), story);
            } else if (story.outcome() == Outcome::Open) {
                type(key);
            } else if (key == escape) {
                running = false;
            }
            render();
        }
    }

private:
    static constexpr int escape = 27;
    static constexpr int enter = 13;
    static constexpr int space = 32;
    static constexpr int backspace = 8;
    static constexpr int extendedKey = 224;
    static constexpr int arrowUp = 72;
    static constexpr int arrowDown = 80;
    static constexpr int pageUp = 73;
    static constexpr int pageDown = 81;
    static constexpr int page = 10;
    static constexpr std::size_t longestInput = 80;
    static constexpr auto walkingDelay = std::chrono::milliseconds(500);
    static constexpr auto runningDelay = std::chrono::milliseconds(25);
    static constexpr auto keyDelay = std::chrono::milliseconds(10);

    Story story;
    Level level;
    Screen screen{Hud::width, Hud::height};
    Hud hud;
    Entity player = level.player();
    std::vector<Entity> entities = level.inhabitants();
    std::mt19937 random{std::random_device{}()};
    std::string input;
    std::vector<Message> chat;
    std::optional<Action> pending;
    std::string shownItem;
    std::ofstream playtest{"playtest.log", std::ios::app};
    int turn = 0;
    bool running = true;

    void scroll(int key) {
        switch (key) {
            case arrowUp:
                return hud.scrollChat(1, chat);
            case arrowDown:
                return hud.scrollChat(-1, chat);
            case pageUp:
                return hud.scrollChat(page, chat);
            case pageDown:
                return hud.scrollChat(-page, chat);
        }
    }

    void say(const std::string& text, bool fromPlayer) {
        if (!text.empty()) {
            chat.push_back({text, fromPlayer});
        }
        hud.showNewest();
    }

    void decide(int key) {
        const std::optional<Action> taking = story.takingOf(shownItem);
        if (std::tolower(key) == 'e' && taking) {
            act(*taking);
        } else if (key == escape) {
            shownItem.clear();
        }
    }

    void type(int key) {
        if (key == Hud::menuKey) {
            hud.handle(key, story);
        } else if (key == enter) {
            submit();
        } else if (key == escape && pending) {
            pending.reset();
            say("You leave it.", false);
        } else if (key == escape && input.empty()) {
            running = false;
        } else if (key == escape) {
            input.clear();
        } else if (key == backspace && !input.empty()) {
            input.pop_back();
        } else if (key >= ' ' && key <= '~' && input.size() < longestInput) {
            input += static_cast<char>(key);
        }
    }

    void submit() {
        const std::string said = std::exchange(input, "");
        if (said.empty() || (said.size() == 1 && hud.handle(std::tolower(said.front()), story))) {
            return;
        }
        say(said, true);
        if (const std::optional<Action> asked = std::exchange(pending, std::nullopt)) {
            if (said == "y" || said == "yes") {
                act(*asked);
                return;
            }
            if (said == "n" || said == "no") {
                return;
            }
        }
        const Attempt attempt = story.attempt(said);
        const std::string answer = attempt.matched ? "action" : attempt.verb.empty() ? "fallback" : "verb";
        playtest << story.here().title << '\t' << said << '\t' << answer << '\t' << attempt.verb << '\t' << attempt.thing << std::endl;
        if (const int turns = story.turns(attempt.action); turns > 1) {
            pending = attempt.action;
            say("Takes " + std::to_string(turns) + " turns. Do it? y/n", false);
        } else {
            act(attempt.action);
        }
    }

    void act(const Action& action) {
        if (!action.destination.empty()) {
            const Place& goal = story.places().at(action.destination);
            if (!walkTo(goal)) {
                const Place& origin = story.originOf(action);
                story.halt(action, bearings(level, player.position, *goal.position, origin.position.value_or(player.position)));
                say(story.actionText(), false);
                return;
            }
        }
        story.perform(action);
        say(story.actionText(), false);
        shownItem = action.shownItem;
        for (int i = 0; i < story.turns(action); ++i) {
            passTurn();
        }
    }

    enum class Pace { Walking, Running, Stopping };

    bool walkTo(const Place& place) {
        const Position goal = place.position.value_or(player.position);
        Pace pace = Pace::Walking;
        for (Position stop : {story.here().position.value_or(player.position), goal}) {
            for (Position step : Routes(level, player.position).path(stop)) {
                player.position = step;
                passTurn();
                render();
                pace = pauseAfterStep(pace);
                if (pace == Pace::Stopping && player.position != goal) {
                    return false;
                }
            }
        }
        player.position = goal;
        return true;
    }

    Pace pauseAfterStep(Pace pace) {
        const auto start = std::chrono::steady_clock::now();
        while (std::chrono::steady_clock::now() - start < (pace == Pace::Running ? runningDelay : walkingDelay)) {
            const int key = _kbhit() ? _getch() : 0;
            if (key == space) {
                return Pace::Stopping;
            }
            if (key == enter) {
                pace = Pace::Running;
            }
            std::this_thread::sleep_for(keyDelay);
        }
        return pace;
    }

    void passTurn() {
        ++turn;
        wander(level, entities, player.position, random);
    }

    void render() {
        const Item* shown = shownItem.empty() ? nullptr : &story.items().at(shownItem);
        const bool takeable = shown && story.takingOf(shownItem);
        hud.draw(screen, {level, player, entities, story, turn, input, chat, shown, takeable});
        screen.present();
    }
};

std::vector<std::filesystem::path> findAdventures(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> adventures;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (std::filesystem::exists(entry.path() / "story.json")) {
            adventures.push_back(entry.path());
        }
    }
    if (adventures.empty()) {
        throw std::runtime_error("no adventure with a story.json in " + folder.string());
    }
    std::sort(adventures.begin(), adventures.end());
    return adventures;
}

std::vector<std::filesystem::path> findCharacters(const std::filesystem::path& folder) {
    std::vector<std::filesystem::path> characters;
    for (const auto& entry : std::filesystem::directory_iterator(folder)) {
        if (entry.path().extension() == ".json") {
            characters.push_back(entry.path());
        }
    }
    if (characters.empty()) {
        throw std::runtime_error("no character in " + folder.string());
    }
    std::sort(characters.begin(), characters.end());
    return characters;
}

std::filesystem::path choose(const std::string& title, const std::vector<std::filesystem::path>& options) {
    if (options.size() == 1) {
        return options.front();
    }
    std::cout << title << "\n\n";
    for (std::size_t i = 0; i < options.size(); ++i) {
        std::cout << "  " << i + 1 << "  " << options[i].stem().string() << '\n';
    }
    std::string line;
    while (std::cout << "\nNumber: " && std::getline(std::cin, line)) {
        for (std::size_t i = 0; i < options.size(); ++i) {
            if (line == std::to_string(i + 1)) {
                return options[i];
            }
        }
    }
    throw std::runtime_error("nothing chosen");
}

bool check(const std::filesystem::path& adventure) {
    std::vector<std::string> problems;
    try {
        const Story story = loadStory(adventure);
        for (const std::filesystem::path& character : findCharacters(CHARACTERS_DIR)) {
            loadStory(adventure, loadCharacter(character));
        }
        const Level level = loadLevel(adventure, story.scene());
        problems = misplacedPlaces(story, level);
        for (const std::vector<std::string>& found : {unusedWaypoints(story, level), mismatchedExits(story, level), ambiguousWords(story), unusedFlags(story)}) {
            problems.insert(problems.end(), found.begin(), found.end());
        }
    } catch (const std::exception& error) {
        problems.push_back(error.what());
    }
    std::cout << adventure.filename().string() << ": " << (problems.empty() ? "OK" : std::to_string(problems.size()) + " problem(s)") << '\n';
    for (const std::string& problem : problems) {
        std::cout << "  - " << problem << '\n';
    }
    return problems.empty();
}

int main(int argc, char** argv) {
    try {
        if (argc == 2 && std::string(argv[1]) == "--check") {
            bool sound = true;
            for (const std::filesystem::path& adventure : findAdventures(ADVENTURES_DIR)) {
                sound = check(adventure) && sound;
            }
            return sound ? 0 : 1;
        }
        const std::filesystem::path adventure = choose("Adventures", findAdventures(ADVENTURES_DIR));
        const std::filesystem::path character = choose("Characters", findCharacters(CHARACTERS_DIR));
        Console console(Hud::width, Hud::height);
        Game(adventure, character).run();
    } catch (const std::exception& error) {
        std::cerr << error.what() << '\n';
        return 1;
    }
}
