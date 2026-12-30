#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Level.h"
#include "Sight.h"
#include "Terminal.h"
#include "Theme.h"

struct Frame {
    const Level& level;
    const Entity& player;
    const std::vector<Entity>& entities;
    const std::vector<bool>& discovered;
    const Sight& sight;
    const std::vector<std::string>& log;
    int turn;
};

class Hud {
public:
    static constexpr int width = 120;
    static constexpr int height = 31;
    static constexpr int mapWidth = 56;
    static constexpr int mapHeight = 20;

    static Position camera(const Level& level, Position player);

    bool handle(int key);
    void draw(Screen& screen, const Frame& frame) const;

private:
    enum class Window { None, Bag, Character };

    Window window = Window::None;
    int selection = 0;
    int scroll = 0;
    std::size_t theme = 0;

    void toggle(Window target);
    void moveSelection(int delta);
    void drawBag(Screen& screen, const Theme& colors) const;
    void drawCharacter(Screen& screen, const Theme& colors) const;
};
