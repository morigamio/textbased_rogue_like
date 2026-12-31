#include "StoryFile.h"

#include <algorithm>
#include <initializer_list>
#include <iterator>
#include <map>
#include <set>
#include <string_view>

#include "Json.h"
#include "Terminal.h"

namespace {

constexpr int supportedVersion = 1;
const std::map<std::string, Weather> weathers = {{"sunny", Weather::Sunny}, {"cloudy", Weather::Cloudy}, {"rainy", Weather::Rainy}};

void allowOnly(const nlohmann::json& object, std::initializer_list<std::string_view> fields) {
    if (!object.is_object()) {
        throw std::runtime_error("expected an object { ... }");
    }
    for (const auto& [name, value] : object.items()) {
        if (std::find(fields.begin(), fields.end(), name) == fields.end()) {
            throw std::runtime_error("unknown field \"" + name + "\"");
        }
    }
}

std::vector<std::string> names(const nlohmann::json& object, const char* field) {
    if (!object.contains(field)) {
        return {};
    }
    const nlohmann::json& value = object.at(field);
    return value.is_string() ? std::vector{value.get<std::string>()} : value.get<std::vector<std::string>>();
}

Condition conditionOf(const nlohmann::json& object) {
    return {names(object, "if"), names(object, "unless")};
}

Weather weatherOf(const std::string& name) {
    auto weather = weathers.find(name);
    if (weather == weathers.end()) {
        throw std::runtime_error("unknown weather \"" + name + "\"");
    }
    return weather->second;
}

std::map<Weather, int> turnsOf(const nlohmann::json& entry) {
    const nlohmann::json turns = entry.value("turns", nlohmann::json(1));
    std::map<Weather, int> result;
    if (turns.is_object()) {
        for (const auto& [name, count] : turns.items()) {
            result[weatherOf(name)] = count.get<int>();
        }
    } else {
        for (const auto& [name, weather] : weathers) {
            result[weather] = turns.get<int>();
        }
    }
    return result;
}

Outcome outcomeOf(const nlohmann::json& entry) {
    const bool win = entry.value("win", false);
    const bool lost = entry.value("lost", false);
    if (win && lost) {
        throw std::runtime_error("an action cannot be both \"win\" and \"lost\"");
    }
    return win ? Outcome::Won : lost ? Outcome::Lost : Outcome::Open;
}

Action actionOf(const nlohmann::json& entry) {
    allowOnly(entry, {"if", "unless", "whitelist", "blacklist", "text", "goto", "setFlag", "journal", "addStatus", "win", "lost", "gold", "removeStatus", "turns", "addItem", "removeItem", "showItem", "target"});
    return {conditionOf(entry), names(entry, "whitelist"), names(entry, "blacklist"), entry.value("text", ""), entry.value("goto", ""),
            entry.value("setFlag", ""),          entry.value("journal", ""), entry.value("addStatus", ""), outcomeOf(entry),
            entry.value("gold", 0), entry.value("removeStatus", ""), turnsOf(entry), entry.value("target", ""), entry.value("addItem", ""), entry.value("removeItem", ""), entry.value("showItem", "")};
}

Reactions reactionsOf(const nlohmann::json& entry) {
    Reactions result;
    const nlohmann::json verbs = entry.value("verbs", nlohmann::json::object());
    for (const auto& [verb, reactions] : verbs.items()) {
        for (const nlohmann::json& reaction : reactions.is_array() ? reactions : nlohmann::json::array({reactions})) {
            result[verb].push_back(actionOf(reaction));
        }
    }
    return result;
}

Thing thingOf(const nlohmann::json& entry) {
    allowOnly(entry, {"synonyms", "verbs"});
    return {names(entry, "synonyms"), reactionsOf(entry)};
}

Item itemOf(nlohmann::json entry) {
    Item item{entry.at("name").get<std::string>(), entry.at("glyph").get<std::string>(), entry.at("description").get<std::string>(),
              entry.value("slot", ""), entry.value("armor", 0), entry.value("damage", 0), entry.value("keep", false), {}};
    if (glyphs(item.glyph).size() != 1) {
        throw std::runtime_error("\"glyph\" must be a single character");
    }
    if (!item.slot.empty() && std::find(std::begin(equipmentSlots), std::end(equipmentSlots), item.slot) == std::end(equipmentSlots)) {
        throw std::runtime_error("unknown slot \"" + item.slot + "\"");
    }
    for (const char* field : {"name", "glyph", "description", "slot", "armor", "damage", "keep"}) {
        entry.erase(field);
    }
    item.thing = thingOf(entry);
    return item;
}

Presence presenceOf(const nlohmann::json& entry) {
    if (entry.is_string()) {
        return {entry.get<std::string>(), {}};
    }
    allowOnly(entry, {"thing", "if", "unless"});
    return {entry.at("thing").get<std::string>(), conditionOf(entry)};
}

Exit exitOf(nlohmann::json entry) {
    const std::vector<std::string> words = names(entry, "words");
    const std::string description = entry.value("description", "");
    if (words.empty() || entry.value("goto", "").empty()) {
        throw std::runtime_error("an exit needs \"words\" and \"goto\"");
    }
    entry.erase("words");
    entry.erase("description");
    return {words, actionOf(entry), description};
}

std::vector<Variant> variantsOf(const nlohmann::json& place, const char* field) {
    std::vector<Variant> result;
    if (!place.contains(field)) {
        return result;
    }
    const nlohmann::json& value = place.at(field);
    for (const nlohmann::json& entry : value.is_array() ? value : nlohmann::json::array({value})) {
        if (entry.is_string()) {
            result.push_back({{}, entry.get<std::string>()});
        } else {
            allowOnly(entry, {"if", "unless", "text"});
            result.push_back({conditionOf(entry), entry.at("text").get<std::string>()});
        }
    }
    if (result.empty() || !result.back().condition.all.empty() || !result.back().condition.none.empty()) {
        throw std::runtime_error("the last \"" + std::string(field) + "\" must hold without a condition");
    }
    return result;
}

Place placeOf(const nlohmann::json& entry) {
    allowOnly(entry, {"title", "at", "description", "tags", "symbol", "things", "verbs", "journal", "arrival", "exits"});
    Place place{entry.at("title").get<std::string>(), variantsOf(entry, "description"), {}, names(entry, "tags"), entry.value("symbol", ""), {}, reactionsOf(entry), entry.value("journal", ""), variantsOf(entry, "arrival"), {}};
    if (place.description.empty()) {
        throw std::runtime_error("\"description\" is missing");
    }
    for (const nlohmann::json& thing : entry.value("things", nlohmann::json::array())) {
        place.things.push_back(presenceOf(thing));
    }
    for (const nlohmann::json& exit : entry.value("exits", nlohmann::json::array())) {
        place.exits.push_back(exitOf(exit));
    }
    if (entry.contains("at")) {
        place.position = Position{entry.at("at").at(0).get<int>(), entry.at("at").at(1).get<int>()};
    }
    if (!place.symbol.empty() && (glyphs(place.symbol).size() != 1 || !place.position)) {
        throw std::runtime_error("\"symbol\" must be a single character and needs \"at\"");
    }
    return place;
}

void adapt(std::vector<std::string>& known, const nlohmann::json& changes, const std::string& key) {
    const auto only = changes.find('!' + key);
    if (only != changes.end()) {
        known = only->get<std::vector<std::string>>();
    }
    const auto added = changes.value(key, std::vector<std::string>{});
    known.insert(known.end(), added.begin(), added.end());
}

void adaptAll(std::map<std::string, std::vector<std::string>>& known, const nlohmann::json& changes) {
    std::set<std::string> changed;
    for (const auto& [key, synonyms] : changes.items()) {
        changed.insert(key.starts_with('!') ? key.substr(1) : key);
    }
    for (const std::string& key : changed) {
        adapt(known[key], changes, key);
    }
}

Language loadLanguage(const std::filesystem::path& adventure) {
    std::vector<std::string> fillers;
    Language language;
    for (const std::filesystem::path& file : {std::filesystem::path(LANGUAGE_FILE), adventure / "language" / "english.json"}) {
        if (file != LANGUAGE_FILE && !std::filesystem::exists(file)) {
            continue;
        }
        const nlohmann::json root = readJson(file);
        try {
            allowOnly(root, {"fillers", "!fillers", "back", "!back", "path", "!path", "directions", "verbs"});
            adapt(fillers, root, "fillers");
            adapt(language.back, root, "back");
            adapt(language.path, root, "path");
            adaptAll(language.directions, root.value("directions", nlohmann::json::object()));
            adaptAll(language.verbs, root.value("verbs", nlohmann::json::object()));
        } catch (const std::exception& error) {
            throw std::runtime_error(file.string() + ": " + error.what());
        }
    }
    language.fillers = {fillers.begin(), fillers.end()};
    return language;
}

std::map<std::string, Item> loadItems(const std::filesystem::path& file) {
    std::map<std::string, Item> items;
    if (!std::filesystem::exists(file)) {
        return items;
    }
    const nlohmann::json root = readJson(file);
    for (const auto& [id, entry] : root.items()) {
        try {
            items.emplace(id, itemOf(entry));
        } catch (const std::exception& error) {
            throw std::runtime_error(file.string() + ", item \"" + id + "\": " + error.what());
        }
    }
    return items;
}

}

Character loadCharacter(const std::filesystem::path& file) {
    const nlohmann::json root = readJson(file);
    std::string where = file.string();
    try {
        allowOnly(root, {"name", "class", "level", "xp", "hp", "maxHp", "mp", "maxMp", "strength", "dexterity", "intelligence", "speed", "gold", "items"});
        Character hero;
        hero.name = root.at("name").get<std::string>();
        hero.calling = root.at("class").get<std::string>();
        hero.level = root.at("level").get<int>();
        hero.experience = root.at("xp").get<int>();
        hero.health = root.at("hp").get<int>();
        hero.maxHealth = root.at("maxHp").get<int>();
        hero.mana = root.at("mp").get<int>();
        hero.maxMana = root.at("maxMp").get<int>();
        hero.strength = root.at("strength").get<int>();
        hero.dexterity = root.at("dexterity").get<int>();
        hero.intelligence = root.at("intelligence").get<int>();
        hero.speed = root.at("speed").get<int>();
        hero.gold = root.at("gold").get<int>();
        if (hero.maxHealth < 1 || hero.maxMana < 1) {
            throw std::runtime_error("\"maxHp\" and \"maxMp\" must be at least 1");
        }
        const nlohmann::json items = root.value("items", nlohmann::json::object());
        for (const auto& [id, entry] : items.items()) {
            where = file.string() + ", item \"" + id + "\"";
            nlohmann::json description = entry;
            hero.carried[id] = entry.value("count", 1);
            if (hero.carried[id] < 1) {
                throw std::runtime_error("\"count\" must be at least 1");
            }
            description.erase("count");
            hero.items.emplace(id, itemOf(description));
        }
        return hero;
    } catch (const std::exception& error) {
        throw std::runtime_error(where + ": " + error.what());
    }
}

Story loadStory(const std::filesystem::path& adventure, const Character& hero) {
    const std::filesystem::path file = adventure / "story.json";
    const std::filesystem::path placesFile = adventure / "places.json";
    const std::filesystem::path thingsFile = adventure / "things.json";
    const nlohmann::json root = readJson(file);
    const nlohmann::json placeEntries = readJson(placesFile);
    const nlohmann::json thingEntries = std::filesystem::exists(thingsFile) ? readJson(thingsFile) : nlohmann::json::object();
    std::string where = file.string();
    try {
        allowOnly(root, {"version", "scene", "weather", "start", "things", "verbs", "fallback"});
        if (root.at("version").get<int>() != supportedVersion) {
            throw std::runtime_error("this engine reads version " + std::to_string(supportedVersion));
        }
        std::map<std::string, Place> places;
        for (const auto& [id, entry] : placeEntries.items()) {
            where = placesFile.string() + ", place \"" + id + "\"";
            places.emplace(id, placeOf(entry));
        }
        Vocabulary vocabulary{{}, {}, {}, root.value("fallback", "Nothing happens."), {}};
        for (const auto& [id, entry] : thingEntries.items()) {
            where = thingsFile.string() + ", thing \"" + id + "\"";
            vocabulary.things.emplace(id, thingOf(entry));
        }
        where = adventure.string();
        for (const nlohmann::json& thing : root.value("things", nlohmann::json::array())) {
            vocabulary.everywhere.push_back(presenceOf(thing));
        }
        vocabulary.language = loadLanguage(adventure);
        vocabulary.answers = root.value("verbs", std::map<std::string, std::string>{});
        return Story(root.at("scene").get<std::string>(), weatherOf(root.value("weather", "sunny")), std::move(places),
                     root.at("start").get<std::string>(), std::move(vocabulary),
                     loadItems(adventure / "items.json"), hero);
    } catch (const std::exception& error) {
        throw std::runtime_error(where + ": " + error.what());
    }
}
