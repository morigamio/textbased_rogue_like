#pragma once

#include <map>
#include <string>
#include <variant>

enum class Rarity { Common, Uncommon, Rare, Epic, Legendary };

struct Weapon {
    int damage;
    Rarity rarity;
};

struct Armor {
    int armor;
    Rarity rarity;
};

struct Potion {
    int health;
    int mana;
};

struct Item {
    int id;
    std::string name;
    std::string description;
    int weight;
    std::variant<Weapon, Armor, Potion> kind;
};

class Inventory {
public:
    void add(const Item& item) {
        ++slots.try_emplace(item.id, item).first->second.quantity;
        totalWeight += item.weight;
    }

    int weight() const { return totalWeight; }

private:
    struct Slot {
        Item item;
        int quantity = 0;
    };

    std::map<int, Slot> slots;
    int totalWeight = 0;
};
