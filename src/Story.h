#pragma once

#include <map>
#include <optional>
#include <set>
#include <string>
#include <string_view>
#include <vector>

#include "Language.h"
#include "Level.h"

enum class Weather { Sunny, Cloudy, Rainy };
enum class Outcome { Open, Won, Lost };

inline constexpr std::string_view equipmentSlots[] = {"Head", "Amulet", "Chest", "Hands", "Legs", "Weapon", "Offhand", "Ring", "Feet"};

struct Condition {
    std::vector<std::string> all;
    std::vector<std::string> none;

    bool holds(const std::set<std::string>& flags) const;
};

struct Action {
    Condition condition;
    std::vector<std::string> whitelist;
    std::vector<std::string> blacklist;
    std::string text;
    std::string destination;
    std::string flag;
    std::string insight;
    std::string status;
    Outcome outcome = Outcome::Open;
    int gold = 0;
    std::string curedStatus;
    std::map<Weather, int> turns;
    std::string target;
    std::string gainedItem;
    std::string lostItem;
    std::string shownItem;
};

using Reactions = std::map<std::string, std::vector<Action>>;

struct Reference {
    std::string word;
    Condition condition;
};

struct Interactable {
    std::vector<Reference> references;
    Reactions verbs;
};

struct Presence {
    std::string id;
    Condition condition;
};

struct Vocabulary {
    Language language;
    std::map<std::string, std::string> answers;
    std::map<std::string, Interactable> interactables;
    std::string fallback;
    std::vector<Presence> everywhere;
};

struct Item {
    std::string label;
    std::string glyph;
    std::string description;
    std::string slot;
    int armor;
    int damage;
    bool keep;
    Interactable interactable;
};

struct Character {
    std::string name;
    std::string calling;
    int level = 1;
    int experience = 0;
    int health = 1;
    int maxHealth = 1;
    int mana = 0;
    int maxMana = 0;
    int strength = 0;
    int dexterity = 0;
    int intelligence = 0;
    int speed = 0;
    int gold = 0;
    std::map<std::string, Item> items;
    std::map<std::string, int> carried;
};

struct Attempt {
    std::string verb;
    std::string interactable;
    bool matched;
    Action action;
};

struct Variant {
    Condition condition;
    std::string text;
    std::string flag;
};

struct Symbol {
    Condition condition;
    std::string glyph;
    std::optional<Color> color;
};

struct Exit {
    Interactable way;
    Action action;
    std::string description;
};

struct Place {
    std::string title;
    std::vector<Variant> description;
    std::optional<Position> position;
    std::vector<std::string> tags;
    std::vector<Symbol> symbols;
    std::vector<Presence> interactables;
    Reactions verbs;
    std::string journal;
    std::vector<Variant> arrival;
    std::vector<Exit> exits;
    std::vector<Presence> items;
};

class Story {
public:
    Story(std::string scene, Weather weather, std::map<std::string, Place> places, std::string start, Vocabulary vocabulary = {}, std::map<std::string, Item> items = {}, Character hero = {});

    const std::string& scene() const { return sceneName; }
    const std::map<std::string, Place>& places() const { return allPlaces; }
    const Place& here() const { return journey ? journey->wayside : allPlaces.at(current); }
    std::string description() const { return fitting(here().description)->text; }
    const Symbol* symbolOf(const Place& place) const;
    const std::string& actionText() const { return lastText; }
    Outcome outcome() const { return currentOutcome; }
    const std::vector<std::string>& journal() const { return insights; }
    const std::vector<std::string>& statuses() const { return activeStatuses; }
    const Character& hero() const { return character; }
    Weather weather() const { return currentWeather; }
    int turns(const Action& action) const { return action.turns.at(currentWeather); }

    const Vocabulary& vocabulary() const { return knownWords; }
    const std::map<std::string, Item>& items() const { return knownItems; }
    const std::map<std::string, int>& carried() const { return character.carried; }
    Attempt attempt(const std::string& input) const;
    std::optional<Action> takingOf(const std::string& item) const;
    void perform(const Action& action);
    void halt(const Action& travel);

private:
    struct Journey {
        Action onward;
        Action back;
        Place wayside;
    };

    const std::string& originId(const Action& travel) const;
    std::vector<std::string> namesOf(const std::string& from, const std::string& to) const;
    std::string pathDescription(const std::string& from, const std::string& to) const;
    bool holds(const Condition& condition) const;
    std::vector<std::string> wordsOf(const std::vector<Reference>& references) const;
    const Variant* fitting(const std::vector<Variant>& variants) const;
    bool offers(const Action& action) const;
    std::map<std::string, Interactable> waysOut() const;
    Exit followPath() const;
    std::map<std::string, Interactable> presentInteractables() const;
    const Action* reaction(const Reactions& reactions, const std::string& verb, const std::vector<std::string>& named) const;

    std::string sceneName;
    Weather currentWeather;
    std::map<std::string, Place> allPlaces;
    std::string current;
    std::string cameFrom;
    std::optional<Journey> journey;
    std::set<std::string> visited;
    bool returning = false;
    Vocabulary knownWords;
    std::map<std::string, Item> knownItems;
    Character character;
    std::set<std::string> flags;
    std::string lastText;
    Outcome currentOutcome = Outcome::Open;
    std::vector<std::string> insights;
    std::vector<std::string> activeStatuses;
};
