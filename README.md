# textbased_rogue_like

A story-driven, turn-based RPG engine in which a whole adventure is defined in JSON and pixel maps, without writing code.

The engine is built once; new adventures are written as data. An adventure consists of

- **JSON files** for places, interactables, items, their actions (look, inspect, go to, ...) and what those actions reveal, and for rules;
- **pixel maps**: PNG images, one pixel per map cell. A JSON legend says what each colour stands for; places in the JSON refer to cells on the map.

## Status

Early prototype.

### Adventures

Every folder in `adventures/` that holds a `story.json` is an adventure. To play someone else's, copy its folder there; with more than one, the game asks which to play.

```
adventures/
  first_campaign/
    story.json
    places.json
    interactables.json
    items.json
    legend.json
    scenes/
      level2.png
```

- `story.json`: where it begins and what holds everywhere
- `places.json`: the places the hero can be at, each under its key
- `interactables.json` (optional): what the player can do something with but not carry, each under its key; places refer to these keys
- `items.json` (optional): what the hero can carry, each under its key; places refer to these keys too
- `language/english.json` (optional): changes to the words of the engine, see below
- `scenes/`: the maps, one PNG per scene; `scene` in `story.json` names the one that is played
- `legend.json`: what each colour on the maps means: glyph, name, description, `walkable`, `hidden` and `role` (`ground`, `start`, `waypoint`, `path`, `wanderer`). What is `hidden` looks like the ground until the hero walks over it. A waypoint needs no glyph, because its place has a `symbol`. A tile has the colour it was painted in, unless `displayColor` sets another one.

The verbs every adventure can use, with their synonyms, are in `language/english.json`, together with the words that are ignored.

An adventure can bring its own `language/english.json` of the same form. A list adds words. With an exclamation mark before the key only the words in the list count. `fillers`, `back` (words for the way the hero came) and `path` (words for the path itself) and the lists in `directions` work the same way:

```json
{
    "verbs": {
        "enchant": ["bewitch"],
        "!climb": ["ascend"]
    }
}
```

### Characters

Every JSON file in `characters/` is a character that can play any adventure: name, class, stats, gold and `items`. The items are described there in full, as in `items.json` plus a `count`, so character and adventure do not depend on each other. The game does not write changes back yet.

### Story format

The player types what to do. There are places, interactables and items in them, and verbs that say what happens.

`story.json` holds `version`, `scene`, `weather` (`sunny`, `cloudy` or `rainy`), the `start` place, `verbs`, the general answers, and `interactables` that are everywhere, such as the hero's clothes.

A place has a `title`, a `description`, shown at the top while the hero is there, `interactables`, `items` that lie there, `lookAround`, the answer to looking around, `verbs` for other things that need neither, `arrival`, the answer in the history on getting there unless the action has a `text` of its own, `journal`, an insight for the Journal on arrival, `tags` that say what the place is, such as `underwater`, and optionally `at`, its cell on the map (`[column, row]`, counted from 0), together with `symbol`, what it looks like there: a `glyph` and a `color` such as `#ffd75f`, without which it has the accent colour of the theme. `symbol` can be a list with conditions, of which the last has none; `visited` only counts at the place itself, so use a flag for what the hero has found. `at` must be a pixel with the role `waypoint` or the start; `--check` also reports waypoint pixels without a place, words with two meanings at one place, exits without a painted path, painted paths without an exit, and flags that are set but never asked for. Without `at` the hero stays put, for example when diving.

`description` and `arrival` can be a list, of which the first entry whose condition holds counts; the last one has no condition. In `arrival` an entry can also have `setFlag`. `visited` holds when the hero has been at this place before, without any action setting it:

```json
"arrival": [{ "if": "visited", "text": "You are back at the fork." }, "You reach a fork."]
```

The hero travels on painted paths only: pixels with the role `path`, from one waypoint to the next. Every painted path is an exit of the places at both ends. An exit is an action with `references`, what the player can call this way at this place, and `goto`, the place at the other end. An exit without `goto` is blocked and only answers with its `text`. An exit is an interactable that knows going, taking the path and being looked at, nothing else:

```json
"exits": [
    { "references": ["west", { "references": ["darklake", "lake"], "if": "read_signpost" }], "lookAt": "You see a bridge.", "goto": "bridge" },
    { "references": ["south"], "text": "You are too afraid." }
]
```

While walking, Enter makes the hero run and the space bar stops them on the spot. From there "go on" leads to the goal and "go back" to where they came from. Directions such as "west" only count at a place whose exits list them. An exit can have a `description`, shown at the top while the hero stands on this path, in either direction. What the action of an exit does happens on arrival.

Of several exits with the same `references`, the first whose condition holds counts. The word needs a verb of moving ("go west"), or "take" together with a word for the path ("take the path west"). "go back" takes the exit the hero came from and needs no entry. "follow the path" takes the only exit that does not lead back; if there are several, the game names the first word of each and asks.

| Field of an action | Meaning |
|---|---|
| `if`, `unless` | flags, statuses or carried items that must, or must not, hold; one name or a list |
| `whitelist`, `blacklist` | place tags: only at places with one of these tags, or not at places with one of them; without either the action is offered everywhere |
| `text` | the answer to the action, shown in the history below what the player typed |
| `goto` | the place this leads to; the hero walks there on the map, or simply appears there if no path leads to it; a way along a path belongs in `exits` |
| `setFlag` | a flag that is set from now on |
| `journal` | an insight for the Journal |
| `addStatus`, `removeStatus` | a status such as Wet |
| `turns` | how long it takes, 1 by default; or per weather, `{ "sunny": 3, "cloudy": 5 }`, and then it is only possible in the weathers listed |
| `gold` | coins gained |
| `showItem` | the key of an item to show in a window with its stats; if an action with `addItem` for it is possible at this place, it can be taken from there |
| `addItem`, `removeItem` | the key of an item gained or used up; with `removeItem` the action is only possible while the item is carried |
| `win`, `lost` | `true` ends the game and shows the `text` in the final window; `false` by default |

The three files work together:

```json
// story.json
"verbs": { "climb": "You find no hold." }

// interactables.json
"dead_tree_lake": {
    "references": ["tree", "trunk"],
    "lookAt": "Grey and bare.",
    "verbs": { "climb": { "goto": "treetop" } }
}

// places.json
"lake": {
    "interactables": ["dead_tree_lake", { "id": "shadow", "if": "saw_shadow" }],
    "lookAround": "The sun shines on the grass around you."
}
```

Behind a verb of an interactable stands an action, or a list of them, of which the first whose condition holds is taken. With `target`, the key of a second interactable, it only counts if that one is named too: `"target": "dark_water"` tells "throw the stone into the lake" from "throw the stone". Put the entries with `target` first. If the interactable does not know the verb, the answer in `verbs` is given; without one, or if no verb is recognised, the `fallback` in `story.json`. Neither costs a turn. An action that takes more than one turn is only done after asking the player.

If several verbs are named, the first that fits counts, so "go for a swim" means swimming. If only a verb is typed, the `verbs` of the place answer, otherwise the only interactable that fits is meant; if several fit, the verb answers.

Interactables, items and exits all have `references`, `lookAt` and `examine`. `references` is the list of words the player can use for them; words that only count under a condition stand in a group of their own, as above. `lookAt` is the answer to looking at it: a text, or an action such as `{ "text": "...", "setFlag": "..." }`, or a list of them with conditions. `examine` has the same form and is the answer to examining it from close by; without it `lookAt` is given. Without either the general answers to `look` and `examine` are given. The words for looking and examining are in `language/english.json`, so neither belongs in `verbs`. The key itself always counts as one, for items the `label` too; plurals and words like "the" do not matter.

An item is an interactable the hero can carry. It also has a `label`, its name in the inventory:

```json
"bread": {
    "label": "Bread",
    "glyph": "%",
    "description": "A little dry, but it fills you up.",
    "verbs": { "eat": { "removeItem": "bread", "text": "You eat a piece of bread." } }
}
```

With a `slot` (Head, Amulet, Chest, Hands, Legs, Weapon, Offhand, Ring, Feet) it is worn instead of lying in the bag, and `armor` and `damage` count. `keep` says whether the hero may take the item into other adventures, `false` by default; it has no effect until characters are saved.

Everything typed is appended to `playtest.log` in the folder the game was started from: place, input, who answered (`action`, `verb` or `fallback`), verb and interactable.

Check all adventures without playing them:

```
build\Release\textbased_rogue_like.exe --check
```

Mistyped fields, unknown places and flags that no action sets are reported when the game starts.

What works:

- HUD with Hero, Status, Belt, the description of the place, map view, Journal and the history of inputs and answers, which scrolls with the arrow and page keys
- A character menu with the tabs Inventory and Character, three colour themes
- Places with actions, conditions and consequences, read from the story file
- Creatures that wander around the spot where they were drawn, one step per turn, after the player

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
| typing, then `Enter` | say what the hero does |
| `Enter` / `Space` while walking | run / stop |
| `↑` / `↓`, `Page Up` / `Page Down` | scroll the history |
| `Tab` | open the character menu where it was last left, or close it |
| `q` / `e` in the menu | tab to the left / right |
| `w` / `s` in the menu | move the selection |
| `t`, then `Enter` | switch colour theme |
| `Esc` | close the menu, clear the input or quit |
