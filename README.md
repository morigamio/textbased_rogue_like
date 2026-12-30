# textbased_rogue_like

A story-driven, turn-based RPG engine with an old-school ASCII look.

For now it runs in the Windows console. A later move to its own window is kept open: the same character grid, nicer fonts and true colours, maybe tilesets instead of characters. Only the screen output and the key input talk to the console, so the rest of the engine, the adventures and the maps would stay as they are.

The goal: build the engine once, then write new adventures without touching code.
An adventure is meant to consist of

- **JSON files** for places, things, their actions (look, inspect, go to, ...) and what those actions reveal, and for rules;
- **pixel maps**: PNG images drawn in Paint, one pixel per map cell. One image says what each cell shows, a second one covering the same region says which area each cell belongs to and where its travel points are. A JSON legend maps the colours to tiles and areas.

## Status

Early prototype. The game currently uses a built-in map and dummy content, and is not loaded from JSON or pixel maps yet.

What works:

- HUD with Hero, Status, Belt, region strip, map view, Log, Journal and *You see*
- Bag (`i`) and Character (`c`) windows, three colour themes (`t`)
- Turn-based movement by choosing what you see: step toward, go there, look at, look around
- Two areas connected by travel points
- Hidden things that only show up when you are close, and stop you when you find them

## Build

Requires Windows, Visual Studio 2022 or newer (MSVC) and CMake 3.20 or newer.

```
cmake -S . -B build
cmake --build build --config Release
build\Release\textbased_rogue_like.exe
```

The first configure downloads [nlohmann/json](https://github.com/nlohmann/json).
Alternatively open the folder in Visual Studio with *File → Open → Folder*.

Run the tests with `ctest --test-dir build -C Release`.

## Controls

| Key | Action |
|-----|--------|
| `1`–`7` | choose something you see |
| `s` | step toward it |
| `g` | go there |
| `l` | look at it, or look around when nothing is chosen |
| `i` / `c` | open or close the Bag / Character window |
| `w` / `s` | move the selection inside a window |
| `t` | switch colour theme |
| `Esc` | close the window, clear the choice, or quit |
