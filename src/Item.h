#pragma once
#include <string>

using namespace std;

enum Type {
	Weapon,
	Armor,
	Consumable
};

enum Rarity {
	Common,
	Uncommon,
	Rare,
	Epic,
	Legendary
};

class Item {
public:
	int id;
	string name;
	string description;
	int weight;
};

class Weapon : Item {
	int damage;
	Rarity rarity;
};

class Armor : Item {
	int armorValue;
	Rarity rarity;
};
class Potions : Item {
	int hpPlus; // amount of health restored
	int mpPlus; // amount of mana restored
};