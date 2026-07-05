#pragma once
#include <string>
#include "Screen.h"
#include "Entity.h"
#include "Inventory.h"
#include "Map.h"

class Game {

public:
	Game(int rows, int cols) :
		player(21, 9),
		screen(rows, cols) {
	};
	~Game() = default;
	void run();

private:
	enum InputKey {
		UP = 'w', DOWN = 's', LEFT = 'a', RIGHT = 'd', ESC = 27, ENTER = 13
	};
	bool m_running = true;

	Map map;
	Screen screen;
	Entity player;
	Inventory inventory;
	std::vector<Entity> entities; // e.g. monsters, items, etc.

	void input();
	void update();
	void render();
};

