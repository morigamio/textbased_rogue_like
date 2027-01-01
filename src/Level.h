#pragma once

#include <algorithm>
#include <cstddef>
#include <stdexcept>
#include <string>
#include <utility>
#include <vector>

#include "Color.h"

struct Position {
    int x;
    int y;

    bool operator==(const Position&) const = default;
};

enum class Role { Tile, Ground, Start, Waypoint, Path, Wanderer };

struct Kind {
    std::string glyphs;
    Color color;
    std::string name;
    std::string description;
    bool walkable = false;
    bool hidden = false;
    Role role = Role::Tile;

    char glyph(int x) const { return glyphs[x % glyphs.size()]; }
};

struct Entity {
    Position position;
    Position home;
    Kind kind;
};

class Level {
public:
    Level(int width, std::vector<Kind> legend, std::vector<std::size_t> cells)
        : columns(width), kinds(std::move(legend)), cells(std::move(cells)), revealed(this->cells.size()) {
        auto isGround = [](const Kind& kind) { return kind.role == Role::Ground; };
        if (std::count_if(kinds.begin(), kinds.end(), isGround) != 1) {
            throw std::logic_error("the legend needs exactly one colour with the role ground");
        }
        groundKind = std::find_if(kinds.begin(), kinds.end(), isGround) - kinds.begin();
        int starts = 0;
        for (int y = 0; y < height(); ++y) {
            for (int x = 0; x < width; ++x) {
                std::size_t& cell = this->cells[y * width + x];
                const Kind& kind = kinds[cell];
                if (kind.role == Role::Start) {
                    hero = {{x, y}, {x, y}, kind};
                    ++starts;
                    cell = groundKind;
                } else if (kind.role == Role::Wanderer) {
                    wanderers.push_back({{x, y}, {x, y}, kind});
                    cell = groundKind;
                }
            }
        }
        if (starts != 1) {
            throw std::logic_error("the level needs exactly one player start, but has " + std::to_string(starts));
        }
    }

    int width() const { return columns; }
    int height() const { return static_cast<int>(cells.size()) / columns; }
    const Entity& player() const { return hero; }
    const std::vector<Entity>& inhabitants() const { return wanderers; }
    const Kind& ground() const { return kinds[groundKind]; }
    const Kind& at(Position position) const { return kinds[cells[position.y * columns + position.x]]; }

    const Kind& shown(Position position) const {
        const Kind& kind = at(position);
        const bool concealed = kind.hidden && !revealed[position.y * columns + position.x];
        return concealed || kind.role == Role::Waypoint ? ground() : kind;
    }

    void reveal(Position position) { revealed[position.y * columns + position.x] = true; }

    bool contains(Position position) const {
        return position.x >= 0 && position.y >= 0 && position.x < width() && position.y < height();
    }

    bool walkable(Position position) const { return contains(position) && at(position).walkable; }

private:
    int columns;
    std::vector<Kind> kinds;
    std::vector<std::size_t> cells;
    std::vector<bool> revealed;
    std::size_t groundKind = 0;
    Entity hero{{0, 0}, {0, 0}, {"", Color(0)}};
    std::vector<Entity> wanderers;
};
