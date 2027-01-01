#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "Level.h"
#include "Story.h"
#include "Terminal.h"
#include "Theme.h"

struct Message {
    std::string text;
    bool fromPlayer;
};

struct Frame {
    const Level& level;
    const Entity& player;
    const std::vector<Entity>& entities;
    const Story& story;
    int turn;
    const std::string& input;
    const std::vector<Message>& chat;
    const Item* shown;
    bool takeable;
};

class Hud {
public:
    static constexpr int width = 120;
    static constexpr int height = 30;
    static constexpr int mapWidth = 28;
    static constexpr int mapHeight = 11;
    static constexpr int descriptionRows = 5;
    static constexpr int menuKey = 9;

    static int descriptionRowsNeeded(const std::string& description);

    static Position camera(const Level& level, Position player);

    bool handle(int key, const Story& story);
    bool menuOpen() const { return open; }
    void scrollChat(int rows, const std::vector<Message>& chat);
    void showNewest() { chatScroll = 0; }
    void draw(Screen& screen, const Frame& frame) const;

private:
    enum class Tab { Inventory, Character };

    bool open = false;
    Tab tab = Tab::Inventory;
    int selection = 0;
    int scroll = 0;
    int chatScroll = 0;
    std::size_t theme = 0;

    void show(Tab target);
    void drawMenu(Screen& screen, const Theme& colors) const;
    void drawChat(Screen& screen, const Theme& colors, const Frame& frame) const;
    void moveSelection(int delta, const Story& story);
    void drawInventory(Screen& screen, const Theme& colors, const Story& story) const;
    void drawCharacter(Screen& screen, const Theme& colors, const Story& story) const;
};
