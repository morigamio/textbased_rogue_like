#include "Hud.h"

#include <algorithm>
#include <iterator>
#include <optional>
#include <string>
#include <string_view>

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
constexpr Rect beltBox{0, 21, 26, 10};
constexpr Rect regionBox{26, 0, 58, 3};
constexpr Rect mapBox{26, 3, 58, 22};
constexpr Rect logBox{26, 25, 58, 6};
constexpr Rect journalBox{84, 0, 36, 11};
constexpr Rect sightBox{84, 11, 36, 20};
constexpr Rect bagBox{34, 4, 42, 20};
constexpr Rect characterBox{34, 4, 42, 17};

struct BagItem {
    std::string_view glyph;
    std::string_view name;
    std::string_view description;
};

constexpr BagItem bagItems[] = {
    {"!", "Great Firesword", "A heavy blade that never cools. DMG 10, fire, two-handed."},
    {"!", "Hunting Bow", "Light and quiet. DMG 6."},
    {"]", "Wool Cloak", "Warm, a little itchy. ARM 1."},
    {"%", "Health Potion x3", "Restores 20 HP. Smells of cherries."},
    {"%", "Mana Potion x2", "Restores 15 MP. Glows faintly blue."},
    {"%", "Bread x5", "Restores 5 HP. Baked this morning."},
    {"%", "Antidote", "Cures poison."},
    {"!", "Dagger", "Small enough to hide in a boot. DMG 3."},
    {"]", "Leather Gloves", "Worn soft by an old owner. ARM 1."},
    {"%", "Apple x4", "Restores 2 HP."},
    {"!", "Spear", "Keeps trouble at a distance. DMG 7."},
    {"]", "Iron Shield", "Dented, but it held. ARM 3."},
    {"%", "Torch x2", "Lights the dark for a while."},
    {"!", "Mace", "Not elegant, but honest. DMG 8."},
    {"%", "Rope", "Twenty feet of good hemp."},
    {"!", "Hand Axe", "Chops wood and other things. DMG 5."},
    {"]", "Silver Ring", "Cold to the touch. INT +1."},
    {"%", "Cheese", "Restores 4 HP. Strong."},
    {"%", "Old Key", "Fits no lock you have seen yet."},
    {"!", "Rusty Pick", "Better for stone than for foes. DMG 2."},
    {"]", "Fur Hat", "Smells of the forest. ARM 1."},
    {"%", "Elixir", "Restores 50 HP. Rare."},
};

struct Slot {
    std::string_view slot;
    std::string_view item;
    std::string_view stat;
};

constexpr Slot slots[] = {
    {"Head", "] Iron Helm", "ARM 1"},       {"Amulet", "", ""},
    {"Chest", "] Leather Vest", "ARM 2"},   {"Hands", "", ""},
    {"Weapon", "! Rusty Shortsword", "DMG 4"}, {"Offhand", "] Wooden Shield", "ARM 1"},
    {"Ring", "", ""},                        {"Feet", "] Boots", "ARM 0"},
};

constexpr std::string_view belt[] = {"% Health Potion x3", "% Mana Potion x2", "% Bread x5", ""};

constexpr std::string_view journalEntries[] = {
    "You fastened the Iron Helm. It is heavier than it looks.",
    "Under a pile of leaves you found twelve gold coins.",
    "The chest creaked open. Someone had been there before you.",
    "The river was too deep and too fast to cross.",
};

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

void drawHero(Screen& screen, const Theme& colors) {
    Rect box = heroBox;
    panel(screen, colors, box, "Hero");
    int x = box.x + 2;
    screen.text(x, box.y + 1, "Ash the Wanderer", colors.title);
    screen.text(x, box.y + 2, "Human Ranger  Lv 3", colors.dim);
    bar(screen, colors, x, box.y + 4, "HP", 40, 50, colors.health);
    bar(screen, colors, x, box.y + 5, "MP", 12, 40, colors.mana);
    bar(screen, colors, x, box.y + 6, "XP", 120, 300, colors.experience);
    screen.text(x, box.y + 8, "STR 8  DEX 12  INT 6", colors.text);
    screen.text(x, box.y + 9, "DMG 12  ARM 4  SPD 5", colors.text);
    screen.text(x, box.y + 10, "Gold", colors.dim);
    screen.text(x + 5, box.y + 10, "$ 37", colors.accent);
}

void drawStatus(Screen& screen, const Theme& colors) {
    Rect box = statusBox;
    panel(screen, colors, box, "Status");
    screen.text(box.x + 2, box.y + 1, "Rested", colors.text);
    screen.text(box.x + 2, box.y + 2, "Well fed", colors.text);
    screen.text(box.x + 2, box.y + 3, "Poisoned  3 turns", colors.warning);
}

void drawBelt(Screen& screen, const Theme& colors) {
    Rect box = beltBox;
    panel(screen, colors, box, "Belt");
    for (int i = 0; i < static_cast<int>(std::size(belt)); ++i) {
        int y = box.y + 1 + i;
        screen.text(box.x + 2, y, "F" + std::to_string(i + 1), colors.accent);
        screen.text(box.x + 5, y, belt[i].empty() ? "-" : belt[i], belt[i].empty() ? colors.dim : colors.text);
    }
    screen.text(box.x + 2, box.y + 6, "[i] Bag  [c] Character", colors.dim);
}

void drawRegion(Screen& screen, const Theme& colors, std::string_view area, int turn) {
    Rect box = regionBox;
    panel(screen, colors, box, area);
    screen.text(box.x + 2, box.y + 1, "Morning · The fog is lifting.", colors.text);
    std::string counter = "Turn " + std::to_string(turn);
    screen.text(box.x + box.w - 2 - static_cast<int>(counter.size()), box.y + 1, counter, colors.dim);
}

void drawMap(Screen& screen, const Theme& colors, const Frame& frame) {
    Rect box = mapBox;
    Position corner = Hud::camera(frame.level, frame.player.position);
    std::optional<Position> highlight;
    if (frame.sight.selected) {
        highlight = frame.sight.targets[*frame.sight.selected].anchor;
    }
    auto draw = [&](Position position, char glyph, std::uint8_t color) {
        int column = position.x - corner.x;
        int row = position.y - corner.y;
        if (column >= 0 && row >= 0 && column < Hud::mapWidth && row < Hud::mapHeight) {
            std::uint8_t background = position == highlight ? colors.selection : 0;
            screen.put(box.x + 1 + column, box.y + 1 + row, {std::string(1, glyph), color, background});
        }
    };
    for (int y = corner.y; y < corner.y + Hud::mapHeight; ++y) {
        for (int x = corner.x; x < corner.x + Hud::mapWidth; ++x) {
            char glyph = frame.level.glyph(x, y);
            if (concealed(glyph) && !frame.discovered[y * frame.level.width() + x]) {
                glyph = '.';
            }
            draw({x, y}, glyph, Level::colorOf(glyph));
        }
    }
    for (const Entity& entity : frame.entities) {
        draw(entity.position, entity.glyph, entity.color);
    }
    draw(frame.player.position, frame.player.glyph, frame.player.color);
}

void drawLog(Screen& screen, const Theme& colors, const std::vector<std::string>& log) {
    Rect box = logBox;
    panel(screen, colors, box, "Log");
    int rows = box.h - 2;
    int first = std::max(0, static_cast<int>(log.size()) - rows);
    for (int i = first; i < static_cast<int>(log.size()); ++i) {
        bool newest = i == static_cast<int>(log.size()) - 1;
        screen.text(box.x + 2, box.y + 1 + i - first, log[i], newest ? colors.text : colors.dim);
    }
}

void drawJournal(Screen& screen, const Theme& colors) {
    Rect box = journalBox;
    panel(screen, colors, box, "Journal");
    int textWidth = box.w - 4;
    std::string_view heading = "~ Chapter I: The Village ~";
    screen.text(box.x + 2 + (textWidth - static_cast<int>(heading.size())) / 2, box.y + 1, heading, colors.title);
    int y = box.y + 3;
    int bottom = box.y + box.h - 1;
    for (std::string_view entry : journalEntries) {
        if (y >= bottom) {
            return;
        }
        screen.text(box.x + 2, y, "·", colors.accent);
        for (const std::string& line : wrap(entry, textWidth - 2)) {
            if (y >= bottom) {
                return;
            }
            screen.text(box.x + 4, y++, line, colors.text);
        }
        y++;
    }
}

std::string turns(int count) { return std::to_string(count) + (count == 1 ? " turn" : " turns"); }

void drawSight(Screen& screen, const Theme& colors, const Sight& sight) {
    Rect box = sightBox;
    panel(screen, colors, box, "You see");
    int x = box.x + 2;
    int textWidth = box.w - 4;
    int y = box.y + 1;
    for (const std::string& line : wrap(sight.scene, textWidth)) {
        screen.text(x, y++, line, colors.text);
    }
    if (!sight.note.empty()) {
        y++;
        screen.text(x, y, "»", colors.accent);
        for (const std::string& line : wrap(sight.note, textWidth - 2)) {
            screen.text(x + 2, y++, line, colors.text);
        }
    }
    y++;
    for (std::size_t i = 0; i < sight.targets.size(); ++i) {
        const Target& target = sight.targets[i];
        bool selected = sight.selected == i;
        std::uint8_t background = selected ? colors.selection : 0;
        screen.fill(box.x + 1, y, box.w - 2, 1, background);
        screen.text(x, y, std::to_string(i + 1), colors.accent, background);
        screen.text(x + 2, y, target.name, selected ? colors.title : colors.text, background);
        std::string distance = target.steps == 0 ? "here" : std::to_string(target.steps);
        screen.text(x + textWidth - static_cast<int>(distance.size()), y, distance, colors.dim, background);
        y++;
    }
    y++;
    auto verb = [&](std::string_view key, std::string_view name, int cost) {
        screen.text(x, y, key, colors.accent);
        screen.text(x + 4, y, name, colors.text);
        std::string price = turns(cost);
        screen.text(x + textWidth - static_cast<int>(price.size()), y, price, colors.dim);
        y++;
    };
    if (!sight.selected) {
        verb("[l]", "look around", 1);
        return;
    }
    const Target& target = sight.targets[*sight.selected];
    if (target.steps > 0) {
        verb("[s]", "step toward", 1);
        verb("[g]", "go there", target.steps);
    }
    verb("[l]", "look at it", 1);
}

}

Position Hud::camera(const Level& level, Position player) {
    return {std::clamp(player.x - mapWidth / 2, 0, level.width() - mapWidth),
            std::clamp(player.y - mapHeight / 2, 0, level.height() - mapHeight)};
}

bool Hud::handle(int key) {
    if (key == 't') {
        theme = (theme + 1) % std::size(themes);
        return true;
    }
    if (key == 'i') {
        toggle(Window::Bag);
        return true;
    }
    if (key == 'c') {
        toggle(Window::Character);
        return true;
    }
    if (window == Window::None) {
        return false;
    }
    if (key == escape) {
        window = Window::None;
    } else if (key == 'w' || key == 's') {
        moveSelection(key == 's' ? 1 : -1);
    }
    return true;
}

void Hud::toggle(Window target) {
    window = window == target ? Window::None : target;
    selection = 0;
    scroll = 0;
}

void Hud::moveSelection(int delta) {
    int count = static_cast<int>(window == Window::Bag ? std::size(bagItems) : std::size(slots));
    selection = std::clamp(selection + delta, 0, count - 1);
    scroll = std::clamp(scroll, selection - bagRows + 1, selection);
}

void Hud::draw(Screen& screen, const Frame& frame) const {
    const Theme& colors = themes[theme];
    drawHero(screen, colors);
    drawStatus(screen, colors);
    drawBelt(screen, colors);
    drawRegion(screen, colors, frame.sight.area, frame.turn);
    panel(screen, colors, mapBox, "Map");
    drawMap(screen, colors, frame);
    drawLog(screen, colors, frame.log);
    drawJournal(screen, colors);
    drawSight(screen, colors, frame.sight);
    if (window == Window::Bag) {
        drawBag(screen, colors);
    } else if (window == Window::Character) {
        drawCharacter(screen, colors);
    }
}

void Hud::drawBag(Screen& screen, const Theme& colors) const {
    Rect box = bagBox;
    std::uint8_t background = colors.overlayBackground;
    screen.box(box.x, box.y, box.w, box.h, "Bag", colors.overlayFrame, colors.title, background);
    int x = box.x + 2;
    int inner = box.w - 4;
    screen.text(x, box.y + 1, "All", colors.title, background);
    screen.text(x + 6, box.y + 1, "Weapons   Armor   Potions", colors.dim, background);
    for (int i = 0; i < inner; ++i) {
        screen.put(x + i, box.y + 2, {"─", colors.overlayFrame, background});
        screen.put(x + i, box.y + 14, {"─", colors.overlayFrame, background});
    }
    for (int row = 0; row < bagRows; ++row) {
        int index = scroll + row;
        const BagItem& item = bagItems[index];
        int y = box.y + 3 + row;
        bool selected = index == selection;
        std::uint8_t rowBackground = selected ? colors.selection : background;
        screen.fill(box.x + 1, y, box.w - 2, 1, rowBackground);
        screen.text(x, y, selected ? "▶" : " ", colors.title, rowBackground);
        screen.text(x + 2, y, item.glyph, colors.accent, rowBackground);
        screen.text(x + 4, y, item.name, colors.text, rowBackground);
    }
    int count = static_cast<int>(std::size(bagItems));
    std::string range = "▼ " + std::to_string(scroll + 1) + "-" + std::to_string(scroll + bagRows) + "/" + std::to_string(count);
    screen.text(x, box.y + 13, range, colors.dim, background);
    screen.text(x + inner - 8, box.y + 13, "Wt 41/50", colors.dim, background);
    const BagItem& chosen = bagItems[selection];
    screen.text(x, box.y + 15, chosen.name, colors.title, background);
    int y = box.y + 16;
    for (const std::string& line : wrap(chosen.description, inner)) {
        screen.text(x, y++, line, colors.text, background);
    }
    screen.text(x, box.y + box.h - 2, "[e] use  [b] belt  [d] drop  [i] close", colors.dim, background);
}

void Hud::drawCharacter(Screen& screen, const Theme& colors) const {
    Rect box = characterBox;
    std::uint8_t background = colors.overlayBackground;
    screen.box(box.x, box.y, box.w, box.h, "Character", colors.overlayFrame, colors.title, background);
    int x = box.x + 2;
    int inner = box.w - 4;
    screen.text(x, box.y + 1, "Ash the Wanderer · Human Ranger", colors.title, background);
    for (int i = 0; i < inner; ++i) {
        screen.put(x + i, box.y + 2, {"─", colors.overlayFrame, background});
        screen.put(x + i, box.y + 11, {"─", colors.overlayFrame, background});
    }
    for (int row = 0; row < static_cast<int>(std::size(slots)); ++row) {
        const Slot& slot = slots[row];
        int y = box.y + 3 + row;
        bool selected = row == selection;
        std::uint8_t rowBackground = selected ? colors.selection : background;
        screen.fill(box.x + 1, y, box.w - 2, 1, rowBackground);
        screen.text(x, y, selected ? "▶" : " ", colors.title, rowBackground);
        screen.text(x + 2, y, slot.slot, colors.dim, rowBackground);
        screen.text(x + 11, y, slot.item.empty() ? "-" : slot.item, slot.item.empty() ? colors.dim : colors.text, rowBackground);
        screen.text(x + 31, y, slot.stat, colors.accent, rowBackground);
    }
    screen.text(x, box.y + 12, "Damage", colors.dim, background);
    screen.text(x + 9, box.y + 12, "4 weapon + 8 STR  =  12", colors.text, background);
    screen.text(x, box.y + 13, "Armor", colors.dim, background);
    screen.text(x + 9, box.y + 13, "1 + 2 + 1 + 0     =   4", colors.text, background);
    screen.text(x, box.y + box.h - 2, "[enter] change  [u] unequip  [c] close", colors.dim, background);
}
