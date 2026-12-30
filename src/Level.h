#pragma once

#include <cstdint>
#include <map>
#include <stdexcept>
#include <string>
#include <vector>

struct Position {
    int x;
    int y;

    bool operator==(const Position&) const = default;
};

struct Entity {
    Position position;
    char glyph;
    std::uint8_t color;
};

struct Tile {
    std::uint8_t color;
    bool walkable;
};

class Level {
public:
    Level() {
        for (int y = 0; y < height(); ++y) {
            if (static_cast<int>(rows[y].size()) != width()) {
                throw std::logic_error("level row " + std::to_string(y) + " has the wrong width");
            }
            for (int x = 0; x < width(); ++x) {
                if (rows[y][x] == playerStart) {
                    start = {x, y};
                    rows[y][x] = '.';
                }
                if (!tiles.contains(rows[y][x])) {
                    throw std::logic_error(std::string("level has unknown tile '") + rows[y][x] + "'");
                }
            }
        }
        if (start.x < 0) {
            throw std::logic_error("level has no player start");
        }
    }

    int width() const { return static_cast<int>(rows[0].size()); }
    int height() const { return static_cast<int>(rows.size()); }
    Position playerPosition() const { return start; }

    char glyph(int x, int y) const { return rows[y][x]; }
    std::uint8_t color(int x, int y) const { return colorOf(glyph(x, y)); }
    static std::uint8_t colorOf(char glyph) { return tiles.at(glyph).color; }

    bool walkable(int x, int y) const {
        return x >= 0 && y >= 0 && x < width() && y < height() && tiles.at(glyph(x, y)).walkable;
    }

private:
    static constexpr char playerStart = '@';

    inline static const std::map<char, Tile> tiles = {
        {'.', {95, true}},  {'#', {130, false}}, {'+', {180, true}},  {'<', {223, true}}, {'>', {223, true}},
        {'O', {94, true}},  {'|', {173, false}}, {'-', {173, false}}, {'=', {137, true}}, {'~', {74, false}},
        {'W', {250, true}}, {'A', {244, true}},  {'T', {99, true}},   {'F', {208, true}}, {'P', {39, true}},
        {'*', {28, false}}, {'&', {22, false}},  {'0', {94, true}},   {'!', {15, true}},  {']', {15, true}},
        {'%', {15, true}},
    };

    Position start{-1, -1};

    std::vector<std::string> rows = {
        "########~~##############################################################",
        "#.&&*&..~~....................................&*&.*&..&&.*.&...........#",
        "#..*.....~~.........-----...................&.*&.*&.0&.*&..*...........#",
        "#..........~~~......*|P|*.....................&.*&....&.*&........&....#",
        "#...-----....~~................................&.*&....&*....*..*&*.&..#",
        "#...*|A|*.....~~....&&.......-----...............&.............*&.*.*&.#",
        "#..............~~...&&&......*|T|*...........................**...**&*.#",
        "#.............*~~*................................................&....#",
        "#..&.*.&.......==...@................................&.&..&............#",
        "#....*&.&*.....==......*..................&.*&........*.&.*............#",
        "#.............*~~*..*.&.&................&*.&......*.&..*.&..*.........#",
        "#..&...........~~...........*.............&..........*......&..........#",
        "#......*.......~~.......&............*...........&................*....#",
        "#.&.............~~............&..............*............&....*.......#",
        "#....*|F|*......~~...&.&.*................&.........*.*.&.*............#",
        "#....-----.......~~~.....................&.*&..........*.......&&.*.&..#",
        "#&.&........*......~~~.......*|W|*.....&.*&...................&.*&..*0.#",
        "#.**.....*.&&.*&.....~~......-----.....&&.*....................&.*&....#",
        "#..&....&&.*&.&&*&...~~................&*.......................&*.<...#",
        "#####################~~#################################################",
    };
};
