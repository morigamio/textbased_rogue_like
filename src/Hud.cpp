#include "Hud.h"

#include <algorithm>
#include <iterator>
#include <string>
#include <string_view>
#include <utility>

namespace {

constexpr int escape = 27;
constexpr int bagRows = 9;

struct Rect {
    int x;
    int y;
    int w;
    int h;
};

constexpr Rect heroBox{0, 0, 26, 12};
constexpr Rect statusBox{0, 12, 26, 9};
constexpr Rect beltBox{0, 21, 26, 9};
constexpr Rect regionBox{26, 0, 58, 7};
constexpr Rect mapBox{26, 7, 58, 23};
constexpr Rect journalBox{84, 0, 36, 12};
constexpr Rect chatBox{84, 12, 36, 18};
constexpr Rect menuBox{34, 4, 42, 20};
constexpr int noticeWidth = 46;
constexpr int chatRows = chatBox.h - 4;
constexpr int chatWidth = chatBox.w - 4;

constexpr int beltSlots = 4;

struct Stack {
    const Item& item;
    int count;

    std::string label() const { return count == 1 ? item.name : item.name + " x" + std::to_string(count); }
};

std::vector<Stack> bagOf(const Story& story) {
    std::vector<Stack> bag;
    for (const auto& [id, count] : story.carried()) {
        const Item& item = story.items().at(id);
        if (item.slot.empty()) {
            bag.push_back({item, count});
        }
    }
    return bag;
}

const Item* wornAt(const Story& story, std::string_view slot) {
    for (const auto& [id, count] : story.carried()) {
        const Item& item = story.items().at(id);
        if (item.slot == slot) {
            return &item;
        }
    }
    return nullptr;
}

int wornTotal(const Story& story, int Item::*stat) {
    int total = 0;
    for (std::string_view slot : equipmentSlots) {
        const Item* item = wornAt(story, slot);
        total += item ? item->*stat : 0;
    }
    return total;
}

void panel(Screen& screen, const Theme& colors, Rect box, std::string_view title) {
    screen.box(box.x, box.y, box.w, box.h, title, colors.frame, colors.title);
}

void bar(Screen& screen, const Theme& colors, int x, int y, std::string_view label, int value, int max, std::uint8_t color) {
    constexpr int length = 10;
    int filled = value * length / max;
    screen.text(x, y, label, colors.dim);
    for (int i = 0; i < length; ++i) {
        screen.put(x + 3 + i, y, {i < filled ? "█" : "░", i < filled ? color : colors.dim});
    }
    screen.text(x + 14, y, std::to_string(value) + "/" + std::to_string(max), colors.text);
}

void drawHero(Screen& screen, const Theme& colors, const Story& story) {
    Rect box = heroBox;
    panel(screen, colors, box, "Hero");
    int x = box.x + 2;
    const Character& hero = story.hero();
    screen.text(x, box.y + 1, hero.name, colors.title);
    screen.text(x, box.y + 2, hero.calling + "  Lv " + std::to_string(hero.level), colors.dim);
    bar(screen, colors, x, box.y + 4, "HP", hero.health, hero.maxHealth, colors.health);
    bar(screen, colors, x, box.y + 5, "MP", hero.mana, hero.maxMana, colors.mana);
    bar(screen, colors, x, box.y + 6, "XP", hero.experience, 100, colors.experience);
    screen.text(x, box.y + 8, "STR " + std::to_string(hero.strength) + "  DEX " + std::to_string(hero.dexterity) + "  INT " + std::to_string(hero.intelligence),
                colors.text);
    screen.text(x, box.y + 9, "DMG " + std::to_string(wornTotal(story, &Item::damage) + hero.strength) + "  ARM " + std::to_string(wornTotal(story, &Item::armor)) + "  SPD " + std::to_string(hero.speed),
                colors.text);
    screen.text(x, box.y + 10, "Gold", colors.dim);
    screen.text(x + 5, box.y + 10, "$ " + std::to_string(hero.gold), colors.accent);
}

void drawBelt(Screen& screen, const Theme& colors, const Story& story) {
    Rect box = beltBox;
    panel(screen, colors, box, "Belt");
    const std::vector<Stack> bag = bagOf(story);
    for (int i = 0; i < beltSlots; ++i) {
        const bool filled = i < static_cast<int>(bag.size());
        int y = box.y + 1 + i;
        screen.text(box.x + 2, y, "F" + std::to_string(i + 1), colors.accent);
        screen.text(box.x + 5, y, filled ? bag[i].item.glyph + " " + bag[i].label() : "-", filled ? colors.text : colors.dim);
    }
    screen.text(box.x + 2, box.y + 6, "[Tab] Character Menu", colors.dim);
}

std::string_view weatherName(Weather weather) {
    switch (weather) {
        case Weather::Sunny:
            return "Sunny";
        case Weather::Cloudy:
            return "Cloudy";
        case Weather::Rainy:
            return "Rainy";
    }
    return "";
}

std::vector<std::string> descriptionLines(const std::string& description) {
    return wrap(description, regionBox.w - 4);
}

void drawRegion(Screen& screen, const Theme& colors, const Story& story, int turn) {
    Rect box = regionBox;
    panel(screen, colors, box, story.here().title);
    const std::string conditions = " " + std::string(weatherName(story.weather())) + " · Turn " + std::to_string(turn) + " ";
    screen.text(box.x + box.w - 2 - static_cast<int>(glyphs(conditions).size()), box.y, conditions, colors.dim);
    int y = box.y + 1;
    for (const std::string& line : descriptionLines(story.description())) {
        screen.text(box.x + 2, y++, line, colors.text);
    }
}

void drawMap(Screen& screen, const Theme& colors, const Frame& frame) {
    Rect box = mapBox;
    Position corner = Hud::camera(frame.level, frame.player.position);
    auto draw = [&](Position position, const std::string& glyph, Color color) {
        int column = position.x - corner.x;
        int row = position.y - corner.y;
        if (column >= 0 && row >= 0 && column < Hud::mapWidth && row < Hud::mapHeight) {
            screen.put(box.x + 1 + column, box.y + 1 + row, {glyph, color});
        }
    };
    auto drawKind = [&](Position position, const Kind& kind) { draw(position, std::string(1, kind.glyph(position.x)), kind.color); };
    for (int y = corner.y; y < corner.y + Hud::mapHeight; ++y) {
        for (int x = corner.x; x < corner.x + Hud::mapWidth; ++x) {
            if (!frame.level.contains({x, y})) {
                continue;
            }
            const Kind& kind = frame.level.at({x, y});
            drawKind({x, y}, kind.hidden ? frame.level.ground() : kind);
        }
    }
    for (const auto& [id, place] : frame.story.places()) {
        if (!place.symbol.empty()) {
            draw(*place.position, place.symbol, colors.accent);
        }
    }
    for (const Entity& entity : frame.entities) {
        drawKind(entity.position, entity.kind);
    }
    drawKind(frame.player.position, frame.player.kind);
}

std::vector<std::string> newestLines(const std::vector<std::string>& entries, int width, int rows, std::string_view bullet) {
    std::vector<std::string> lines;
    for (const std::string& entry : entries) {
        bool first = true;
        for (const std::string& line : wrap(entry, width - 2)) {
            lines.push_back((first ? std::string(bullet) : " ") + ' ' + line);
            first = false;
        }
    }
    if (static_cast<int>(lines.size()) > rows) {
        lines.erase(lines.begin(), lines.end() - rows);
    }
    return lines;
}

void drawEntries(Screen& screen, const Theme& colors, Rect box, std::string_view title, const std::vector<std::string>& entries,
                 std::uint8_t color) {
    panel(screen, colors, box, title);
    int y = box.y + 1;
    for (const std::string& line : newestLines(entries, box.w - 4, box.h - 2, "·")) {
        screen.text(box.x + 2, y++, line, color);
    }
}

void drawStatus(Screen& screen, const Theme& colors, const std::vector<std::string>& statuses) {
    drawEntries(screen, colors, statusBox, "Status", statuses, colors.text);
}

void drawJournal(Screen& screen, const Theme& colors, const std::vector<std::string>& journal) {
    drawEntries(screen, colors, journalBox, "Journal", journal, colors.text);
}

struct ChatLine {
    std::string marker;
    std::string text;
    bool fromPlayer;
};

std::vector<ChatLine> chatLines(const std::vector<Message>& chat) {
    std::vector<ChatLine> lines;
    for (const Message& message : chat) {
        if (message.fromPlayer && !lines.empty()) {
            lines.push_back({"", "", false});
        }
        std::string marker = message.fromPlayer ? ">" : "»";
        for (const std::string& line : wrap(message.text, chatWidth - 2)) {
            lines.push_back({std::exchange(marker, ""), line, message.fromPlayer});
        }
    }
    return lines;
}

void drawNotice(Screen& screen, const Theme& colors, const std::string& heading, const std::vector<std::string>& lines, const std::string& keys) {
    const int height = static_cast<int>(lines.size()) + 8;
    const int left = (Hud::width - noticeWidth) / 2;
    const int top = (Hud::height - height) / 2;
    screen.box(left, top, noticeWidth, height, "", colors.overlayFrame, colors.title, colors.overlayBackground);
    auto centered = [&](int y, const std::string& text, std::uint8_t color) {
        int length = static_cast<int>(glyphs(text).size());
        screen.text(left + (noticeWidth - length) / 2, y, text, color, colors.overlayBackground);
    };
    centered(top + 2, heading, colors.title);
    int row = top + 4;
    for (const std::string& line : lines) {
        screen.text(left + 3, row++, line, colors.text, colors.overlayBackground);
    }
    centered(top + height - 3, keys, colors.dim);
}

void drawOutcome(Screen& screen, const Theme& colors, const Story& story) {
    drawNotice(screen, colors, story.outcome() == Outcome::Won ? "You win" : "You are dead", wrap(story.actionText(), noticeWidth - 6),
               "Press Escape to end the game");
}

std::string statOf(const Item& item) {
    if (item.damage > 0) {
        return "DMG " + std::to_string(item.damage);
    }
    return item.armor > 0 ? "ARM " + std::to_string(item.armor) : "";
}

void drawItem(Screen& screen, const Theme& colors, const Item& item, bool takeable) {
    std::vector<std::string> lines;
    if (!item.slot.empty()) {
        lines = {item.slot + "  " + statOf(item), ""};
    }
    const std::vector<std::string> description = wrap(item.description, noticeWidth - 6);
    lines.insert(lines.end(), description.begin(), description.end());
    drawNotice(screen, colors, item.glyph + " " + item.name, lines, takeable ? "[e] take  [esc] leave it" : "[esc] close");
}

}

int Hud::descriptionRowsNeeded(const std::string& description) {
    return static_cast<int>(descriptionLines(description).size());
}

void Hud::scrollChat(int rows, const std::vector<Message>& chat) {
    const int hidden = std::max(static_cast<int>(chatLines(chat).size()) - chatRows, 0);
    chatScroll = std::clamp(chatScroll + rows, 0, hidden);
}

void Hud::drawChat(Screen& screen, const Theme& colors, const Frame& frame) const {
    Rect box = chatBox;
    panel(screen, colors, box, "Story");
    const std::vector<ChatLine> lines = chatLines(frame.chat);
    const int last = static_cast<int>(lines.size()) - chatScroll;
    const int first = std::max(last - chatRows, 0);
    int y = box.y + 1 + chatRows - (last - first);
    for (int i = first; i < last; ++i, ++y) {
        screen.text(box.x + 2, y, lines[i].marker, colors.accent);
        screen.text(box.x + 4, y, lines[i].text, lines[i].fromPlayer ? colors.dim : colors.text);
    }
    if (chatScroll > 0) {
        screen.text(box.x + box.w - 4, box.y + box.h - 3, "▼", colors.accent);
    }
    if (frame.story.outcome() == Outcome::Open) {
        const std::size_t visible = std::min<std::size_t>(frame.input.size(), chatWidth - 3);
        screen.text(box.x + 2, box.y + box.h - 2, ">", colors.accent);
        screen.text(box.x + 4, box.y + box.h - 2, frame.input.substr(frame.input.size() - visible) + "_", colors.text);
    }
}

Position Hud::camera(const Level& level, Position player) {
    auto corner = [](int center, int view, int size) {
        return size < view ? (size - view) / 2 : std::clamp(center - view / 2, 0, size - view);
    };
    return {corner(player.x, mapWidth, level.width()), corner(player.y, mapHeight, level.height())};
}

bool Hud::handle(int key, const Story& story) {
    if (key == 't') {
        theme = (theme + 1) % std::size(themes);
        return true;
    }
    if (key == menuKey) {
        open = !open;
        moveSelection(0, story);
        return true;
    }
    if (!open) {
        return false;
    }
    if (key == escape) {
        open = false;
    } else if (key == 'q') {
        show(Tab::Inventory);
    } else if (key == 'e') {
        show(Tab::Character);
    } else if (key == 'w' || key == 's') {
        moveSelection(key == 's' ? 1 : -1, story);
    }
    return true;
}

void Hud::show(Tab target) {
    if (tab != target) {
        tab = target;
        selection = 0;
        scroll = 0;
    }
}

void Hud::moveSelection(int delta, const Story& story) {
    int count = static_cast<int>(tab == Tab::Inventory ? bagOf(story).size() : std::size(equipmentSlots));
    selection = std::clamp(selection + delta, 0, std::max(count - 1, 0));
    scroll = std::clamp(scroll, std::max(selection - bagRows + 1, 0), selection);
}

void Hud::draw(Screen& screen, const Frame& frame) const {
    const Theme& colors = themes[theme];
    drawHero(screen, colors, frame.story);
    drawStatus(screen, colors, frame.story.statuses());
    drawBelt(screen, colors, frame.story);
    drawRegion(screen, colors, frame.story, frame.turn);
    panel(screen, colors, mapBox, "Map");
    drawMap(screen, colors, frame);
    drawJournal(screen, colors, frame.story.journal());
    drawChat(screen, colors, frame);
    if (open) {
        drawMenu(screen, colors);
        if (tab == Tab::Inventory) {
            drawInventory(screen, colors, frame.story);
        } else {
            drawCharacter(screen, colors, frame.story);
        }
    }
    if (frame.shown) {
        drawItem(screen, colors, *frame.shown, frame.takeable);
    }
    if (frame.story.outcome() != Outcome::Open) {
        drawOutcome(screen, colors, frame.story);
    }
}

void Hud::drawMenu(Screen& screen, const Theme& colors) const {
    const Rect box = menuBox;
    screen.box(box.x, box.y, box.w, box.h, "", colors.overlayFrame, colors.title, colors.overlayBackground);
    screen.text(box.x + 2, box.y, " Inventory ", tab == Tab::Inventory ? colors.title : colors.dim, colors.overlayBackground);
    screen.text(box.x + 14, box.y, " Character ", tab == Tab::Character ? colors.title : colors.dim, colors.overlayBackground);
    screen.text(box.x + 2, box.y + box.h - 2, "[q/e] tab  [w/s] select  [esc] close", colors.dim, colors.overlayBackground);
}

void Hud::drawInventory(Screen& screen, const Theme& colors, const Story& story) const {
    const std::vector<Stack> bag = bagOf(story);
    Rect box = menuBox;
    std::uint8_t background = colors.overlayBackground;
    int x = box.x + 2;
    int inner = box.w - 4;
    screen.text(x, box.y + 1, "All", colors.title, background);
    screen.text(x + 6, box.y + 1, "Weapons   Armor   Potions", colors.dim, background);
    for (int i = 0; i < inner; ++i) {
        screen.put(x + i, box.y + 2, {"─", colors.overlayFrame, background});
        screen.put(x + i, box.y + 14, {"─", colors.overlayFrame, background});
    }
    int count = static_cast<int>(bag.size());
    int last = std::min(scroll + bagRows, count);
    for (int row = 0; row < last - scroll; ++row) {
        int index = scroll + row;
        int y = box.y + 3 + row;
        bool selected = index == selection;
        std::uint8_t rowBackground = selected ? colors.selection : background;
        screen.fill(box.x + 1, y, box.w - 2, 1, rowBackground);
        screen.text(x, y, selected ? "▶" : " ", colors.title, rowBackground);
        screen.text(x + 2, y, bag[index].item.glyph, colors.accent, rowBackground);
        screen.text(x + 4, y, bag[index].label(), colors.text, rowBackground);
    }
    std::string range = "▼ " + std::to_string(std::min(scroll + 1, last)) + "-" + std::to_string(last) + "/" + std::to_string(count);
    screen.text(x, box.y + 13, range, colors.dim, background);
    screen.text(x + inner - 8, box.y + 13, "Wt  1/50", colors.dim, background);
    if (!bag.empty()) {
        const Stack& chosen = bag[selection];
        screen.text(x, box.y + 15, chosen.label(), colors.title, background);
        int y = box.y + 16;
        for (const std::string& line : wrap(chosen.item.description, inner)) {
            screen.text(x, y++, line, colors.text, background);
        }
    }
}

void Hud::drawCharacter(Screen& screen, const Theme& colors, const Story& story) const {
    Rect box = menuBox;
    std::uint8_t background = colors.overlayBackground;
    int x = box.x + 2;
    int inner = box.w - 4;
    screen.text(x, box.y + 1, story.hero().name + " · " + story.hero().calling, colors.title, background);
    for (int i = 0; i < inner; ++i) {
        screen.put(x + i, box.y + 2, {"─", colors.overlayFrame, background});
        screen.put(x + i, box.y + 12, {"─", colors.overlayFrame, background});
    }
    for (int row = 0; row < static_cast<int>(std::size(equipmentSlots)); ++row) {
        const std::string_view slot = equipmentSlots[row];
        const Item* item = wornAt(story, slot);
        int y = box.y + 3 + row;
        bool selected = row == selection;
        std::uint8_t rowBackground = selected ? colors.selection : background;
        screen.fill(box.x + 1, y, box.w - 2, 1, rowBackground);
        screen.text(x, y, selected ? "▶" : " ", colors.title, rowBackground);
        screen.text(x + 2, y, slot, colors.dim, rowBackground);
        screen.text(x + 11, y, item ? item->glyph + " " + item->name : "-", item ? colors.text : colors.dim, rowBackground);
        screen.text(x + 31, y, item ? statOf(*item) : "", colors.accent, rowBackground);
    }
    const int weapon = wornTotal(story, &Item::damage);
    screen.text(x, box.y + 13, "Damage", colors.dim, background);
    screen.text(x + 9, box.y + 13, std::to_string(weapon) + " weapon + " + std::to_string(story.hero().strength) + " STR  =   " + std::to_string(weapon + story.hero().strength), colors.text, background);
    screen.text(x, box.y + 14, "Armor", colors.dim, background);
    screen.text(x + 9, box.y + 14, std::to_string(wornTotal(story, &Item::armor)), colors.text, background);
    if (const Item* chosen = wornAt(story, equipmentSlots[selection])) {
        int y = box.y + 16;
        for (const std::string& line : wrap(chosen->description, inner)) {
            screen.text(x, y++, line, colors.text, background);
        }
    }
}
