#pragma once
#include <string>
#include <map>
#include "Item.h"

using namespace std;

struct InventorySlot
{
	Item m_item;
	int m_quantity;

	InventorySlot(Item item) {
		m_item = item;
		m_quantity = 1;
	};
};

class Inventory
{
	int m_currentWeight;
	map<int, InventorySlot> m_inventory; // key is item id

public:

	Inventory()
	{
		m_currentWeight = 0;
	}

	void addItem(Item item) {
		// if already exists, increase quantity
		if (m_inventory.find(item.id) != m_inventory.end()) {
			m_inventory[item.id].m_quantity++;
			return;
		}
		// otherwise add
		else {
			m_inventory.insert({ item.id, InventorySlot(item) });
		}

		m_currentWeight += item.weight;
	}

	void removeItem(int id) {
		if (m_inventory.find(id) == m_inventory.end()) {
			return;
		}
		m_inventory[id].m_quantity--;
		m_currentWeight -= m_inventory[id].m_item.weight;
		// if quantity is 0, remove from inventory
		if (m_inventory[id].m_quantity == 0) {
			m_inventory.erase(id);
		}
	}

	Item getItem(int id) {
		return m_inventory[id].m_item;
	}
};