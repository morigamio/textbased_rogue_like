#include "Story.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

const std::string pathId = "path";
const std::string visitedFlag = "visited";

Thing wayOut(std::vector<std::string> words, const Action& action) {
    return {std::move(words), {{"go", {action}}, {"take", {action}}}};
}

void addOnce(std::vector<std::string>& list, const std::string& entry) {
    if (!entry.empty() && std::find(list.begin(), list.end(), entry) == list.end()) {
        list.push_back(entry);
    }
}

}

bool Condition::holds(const std::set<std::string>& flags) const {
    auto known = [&](const std::string& flag) { return flags.contains(flag); };
    return std::all_of(all.begin(), all.end(), known) && std::none_of(none.begin(), none.end(), known);
}

Story::Story(std::string scene, Weather weather, std::map<std::string, Place> places, std::string start,
             Vocabulary vocabulary, std::map<std::string, Item> items, Character hero)
    : sceneName(std::move(scene)),
      currentWeather(weather),
      allPlaces(std::move(places)),
      current(std::move(start)),
      knownWords(std::move(vocabulary)),
      knownItems(std::move(items)),
      character(std::move(hero)) {
    for (const auto& [id, item] : character.items) {
        if (!knownItems.emplace(id, item).second) {
            throw std::runtime_error("the item \"" + id + "\" is in the adventure and in the character");
        }
    }
    std::set<std::string> learnable{visitedFlag};
    visited.insert(current);
    std::set<std::string> tags;
    auto learnFrom = [&](const std::vector<Action>& actions) {
        for (const Action& action : actions) {
            learnable.insert(action.flag);
            learnable.insert(action.status);
        }
    };
    std::map<std::string, Thing> everything = knownWords.things;
    for (const auto& [id, item] : knownItems) {
        learnable.insert(id);
        if (!everything.emplace(id, item.thing).second) {
            throw std::runtime_error("\"" + id + "\" is both a thing and an item");
        }
    }
    for (const auto& [id, thing] : everything) {
        for (const auto& [verb, actions] : thing.verbs) {
            learnFrom(actions);
        }
    }
    for (const auto& [id, place] : allPlaces) {
        for (const auto& [verb, actions] : place.verbs) {
            learnFrom(actions);
        }
        for (const Exit& exit : place.exits) {
            learnFrom({exit.action});
        }
        tags.insert(place.tags.begin(), place.tags.end());
    }
    auto checkFlags = [&](const Condition& condition, const std::string& where) {
        for (const std::vector<std::string>& names : {condition.all, condition.none}) {
            for (const std::string& name : names) {
                if (!learnable.contains(name)) {
                    throw std::runtime_error(where + " asks for \"" + name + "\", but no action sets this flag or adds it as a status, and no item has this key");
                }
            }
        }
    };
    auto checkItem = [&](const std::string& item, const std::string& where) {
        if (!item.empty() && !knownItems.contains(item)) {
            throw std::runtime_error(where + " names the unknown item \"" + item + "\"");
        }
    };
    for (const auto& [verb, answer] : knownWords.answers) {
        if (!knownWords.language.verbs.contains(verb)) {
            throw std::runtime_error("\"verbs\" answers for the unknown verb \"" + verb + "\"");
        }
    }
    auto checkActions = [&](const std::vector<Action>& actions, const std::string& where) {
        for (const Action& action : actions) {
            checkFlags(action.condition, where);
            for (const std::vector<std::string>& names : {action.whitelist, action.blacklist}) {
                for (const std::string& name : names) {
                    if (!tags.contains(name)) {
                        throw std::runtime_error(where + " asks for the tag \"" + name + "\", but no place has it");
                    }
                }
            }
            for (const std::string& item : {action.gainedItem, action.lostItem, action.shownItem}) {
                checkItem(item, where);
            }
            if (!action.destination.empty() && !allPlaces.contains(action.destination)) {
                throw std::runtime_error(where + " goes to the unknown place \"" + action.destination + "\"");
            }
        }
    };
    auto checkVerbs = [&](const Reactions& verbs, const std::string& owner) {
        for (const auto& [verb, actions] : verbs) {
            const std::string where = owner + ", verb \"" + verb + "\"";
            checkActions(actions, where);
            if (!knownWords.language.verbs.contains(verb)) {
                throw std::runtime_error(where + ": unknown verb, add it to language/english.json");
            }
            for (const Action& action : actions) {
                if (!action.target.empty() && !everything.contains(action.target)) {
                    throw std::runtime_error(where + " has the unknown target \"" + action.target + "\"");
                }
            }
        }
    };
    auto checkPresences = [&](const std::vector<Presence>& presences, const std::string& where) {
        for (const Presence& presence : presences) {
            checkFlags(presence.condition, where);
            if (!knownWords.things.contains(presence.thing)) {
                throw std::runtime_error(where + " has the unknown thing \"" + presence.thing + "\"");
            }
        }
    };
    if (!allPlaces.contains(current)) {
        throw std::runtime_error("the story starts at the unknown place \"" + current + "\"");
    }
    for (const auto& [id, place] : allPlaces) {
        for (const std::vector<Variant>& variants : {place.description, place.arrival}) {
            for (const Variant& variant : variants) {
                checkFlags(variant.condition, "place \"" + id + "\"");
            }
        }
        checkPresences(place.things, "place \"" + id + "\"");
        checkVerbs(place.verbs, "place \"" + id + "\"");
        for (const Exit& exit : place.exits) {
            checkActions({exit.action}, "place \"" + id + "\", exit to \"" + exit.action.destination + "\"");
        }
    }
    addOnce(insights, here().journal);
    checkPresences(knownWords.everywhere, "\"things\" in story.json");
    for (const auto& [id, thing] : everything) {
        checkVerbs(thing.verbs, "thing \"" + id + "\"");
    }
}

bool Story::holds(const Condition& condition) const {
    std::set<std::string> known = flags;
    known.insert(activeStatuses.begin(), activeStatuses.end());
    for (const auto& [item, count] : carried()) {
        known.insert(item);
    }
    if (returning) {
        known.insert(visitedFlag);
    }
    return condition.holds(known);
}

std::string Story::fitting(const std::vector<Variant>& variants) const {
    const auto variant = std::find_if(variants.begin(), variants.end(), [&](const Variant& candidate) { return holds(candidate.condition); });
    return variant == variants.end() ? "" : variant->text;
}

bool Story::offers(const Action& action) const {
    const std::vector<std::string>& tags = here().tags;
    auto tagged = [&](const std::string& tag) { return std::find(tags.begin(), tags.end(), tag) != tags.end(); };
    bool allowedHere = action.whitelist.empty() || std::any_of(action.whitelist.begin(), action.whitelist.end(), tagged);
    bool forbiddenHere = std::any_of(action.blacklist.begin(), action.blacklist.end(), tagged);
    const bool affordable = action.lostItem.empty() || carried().contains(action.lostItem);
    return allowedHere && !forbiddenHere && affordable && action.turns.contains(currentWeather) && holds(action.condition);
}

std::map<std::string, Thing> Story::waysOut() const {
    std::map<std::string, Thing> ways;
    std::set<std::vector<std::string>> taken;
    for (std::size_t i = 0; i < here().exits.size(); ++i) {
        const Exit& exit = here().exits[i];
        if (!offers(exit.action) || !taken.insert(exit.words).second) {
            continue;
        }
        std::vector<std::string> words = exit.words;
        if (exit.action.destination == cameFrom) {
            words.insert(words.end(), knownWords.language.back.begin(), knownWords.language.back.end());
        }
        ways["exit " + std::to_string(i)] = wayOut(std::move(words), exit.action);
    }
    return ways;
}

Action Story::followPath() const {
    std::vector<Exit> onward;
    std::vector<Exit> back;
    for (const Exit& exit : here().exits) {
        std::vector<Exit>& ways = exit.action.destination == cameFrom ? back : onward;
        const bool known = std::any_of(ways.begin(), ways.end(), [&](const Exit& way) { return way.action.destination == exit.action.destination; });
        if (offers(exit.action) && !known && !exit.action.destination.empty()) {
            ways.push_back(exit);
        }
    }
    const std::vector<Exit>& ways = onward.empty() ? back : onward;
    if (ways.size() == 1) {
        return ways.front().action;
    }
    Action question;
    question.turns = {{currentWeather, 0}};
    question.text = "The path leads ";
    for (std::size_t i = 0; i < ways.size(); ++i) {
        question.text += (i == 0 ? "" : i + 1 == ways.size() ? " and " : ", ") + ways[i].words.front();
    }
    question.text += ". Which way?";
    return question;
}

std::map<std::string, Thing> Story::presentThings() const {
    std::map<std::string, Thing> present = waysOut();
    if (!present.empty()) {
        present[pathId] = wayOut(knownWords.language.path, followPath());
    }
    for (const std::vector<Presence>& presences : {here().things, knownWords.everywhere}) {
        for (const Presence& presence : presences) {
            if (holds(presence.condition)) {
                present[presence.thing] = knownWords.things.at(presence.thing);
            }
        }
    }
    for (const auto& [id, count] : carried()) {
        const Item& item = items().at(id);
        present[id] = item.thing;
        present[id].synonyms.push_back(item.name);
    }
    return present;
}

const Action* Story::reaction(const Reactions& reactions, const std::string& verb, const std::vector<std::string>& named) const {
    const auto known = reactions.find(verb);
    if (known == reactions.end()) {
        return nullptr;
    }
    const auto found = std::find_if(known->second.begin(), known->second.end(), [&](const Action& action) {
        const bool aimed = action.target.empty() || std::find(named.begin(), named.end(), action.target) != named.end();
        return aimed && offers(action);
    });
    return found == known->second.end() ? nullptr : &*found;
}

Attempt Story::attempt(const std::string& input) const {
    const Language& language = knownWords.language;
    const std::vector<std::string> said = language.words(input);
    const std::map<std::string, Thing> present = presentThings();
    std::map<std::string, std::vector<std::string>> thingNames;
    for (const auto& [id, thing] : present) {
        thingNames[id] = thing.synonyms;
    }
    const Mentions spoken = language.mentioned(said, language.verbs);
    const std::vector<std::string>& verbs = spoken.ids;
    const Mentions things = language.mentioned(said, thingNames);
    std::vector<std::string> named = things.ids;
    std::stable_partition(named.begin(), named.end(), [](const std::string& id) { return id != pathId; });
    if (verbs.empty() && things.unknown.empty()) {
        const std::map<std::string, Thing> ways = waysOut();
        for (const std::string& id : named) {
            if (ways.contains(id)) {
                return {"go", id, true, ways.at(id).verbs.at("go").front()};
            }
        }
    }
    for (const std::string& verb : verbs) {
        for (const std::string& id : named) {
            if (const Action* action = reaction(present.at(id).verbs, verb, named)) {
                return {verb, id, true, *action};
            }
        }
        if (!named.empty() || !spoken.unknown.empty()) {
            continue;
        }
        if (const Action* action = reaction(here().verbs, verb, named)) {
            return {verb, "", true, *action};
        }
        std::vector<Attempt> possible;
        for (const auto& [id, thing] : present) {
            if (const Action* action = reaction(thing.verbs, verb, named)) {
                possible.push_back({verb, id, true, *action});
            }
        }
        if (possible.size() == 1) {
            return possible.front();
        }
    }
    Action nothing;
    const auto answer = verbs.empty() ? knownWords.answers.end() : knownWords.answers.find(verbs.back());
    nothing.text = answer == knownWords.answers.end() ? knownWords.fallback : answer->second;
    nothing.turns = {{currentWeather, 0}};
    return {verbs.empty() ? "" : verbs.back(), named.empty() ? "" : named.front(), false, nothing};
}

std::optional<Action> Story::takingOf(const std::string& item) const {
    std::map<std::string, Thing> sources = presentThings();
    sources[""].verbs = here().verbs;
    for (const auto& [id, thing] : sources) {
        for (const auto& [verb, reactions] : thing.verbs) {
            for (const Action& action : reactions) {
                if (action.gainedItem == item && offers(action)) {
                    return action;
                }
            }
        }
    }
    return std::nullopt;
}

void Story::perform(const Action& action) {
    lastText = action.text;
    currentOutcome = action.outcome;
    character.gold += action.gold;
    if (!action.lostItem.empty() && --character.carried.at(action.lostItem) == 0) {
        character.carried.erase(action.lostItem);
    }
    if (!action.gainedItem.empty()) {
        ++character.carried[action.gainedItem];
    }
    addOnce(insights, action.insight);
    std::erase(activeStatuses, action.curedStatus);
    addOnce(activeStatuses, action.status);
    if (!action.flag.empty()) {
        flags.insert(action.flag);
    }
    if (!action.destination.empty()) {
        const std::vector<Exit>& exits = here().exits;
        if (journey) {
            cameFrom = originId(action);
        } else if (std::any_of(exits.begin(), exits.end(), [&](const Exit& exit) { return exit.action.destination == action.destination; })) {
            cameFrom = current;
        }
        current = action.destination;
        journey.reset();
        returning = !visited.insert(current).second;
        addOnce(insights, here().journal);
        if (lastText.empty()) {
            lastText = fitting(here().arrival);
        }
    }
}

const Place& Story::originOf(const Action& travel) const {
    return allPlaces.at(originId(travel));
}

const std::string& Story::originId(const Action& travel) const {
    if (!journey) {
        return current;
    }
    return travel.destination == journey->onward.destination ? journey->back.destination : journey->onward.destination;
}

void Story::halt(const Action& travel, const std::map<std::string, Bearing>& bearings) {
    const std::string from = originId(travel);
    const std::string to = travel.destination;
    Action onward = travel;
    onward.condition = {};
    onward.whitelist.clear();
    onward.blacklist.clear();
    Action back;
    back.destination = from;
    back.turns = {{currentWeather, 1}};
    if (journey) {
        back = journey->onward.destination == from ? journey->onward : journey->back;
    }
    Exit ahead{namesOf(from, to), onward, ""};
    Exit behind{namesOf(to, from), back, ""};
    std::vector<Exit> blocked;
    for (const auto& [direction, bearing] : bearings) {
        const auto words = knownWords.language.directions.find(direction);
        if (words == knownWords.language.directions.end()) {
            continue;
        }
        if (bearing.way == Way::Blocked) {
            Action answer;
            answer.turns = {{currentWeather, 0}};
            answer.text = bearing.text.empty() ? "The path does not lead there." : bearing.text;
            blocked.push_back({words->second, answer, ""});
        } else {
            std::vector<std::string>& names = bearing.way == Way::Onward ? ahead.words : behind.words;
            names.insert(names.end(), words->second.begin(), words->second.end());
        }
    }
    Place wayside;
    wayside.title = "On the Path";
    wayside.description = {{{}, pathDescription(from, to)}};
    wayside.verbs["go"] = {onward};
    wayside.exits = {ahead, behind};
    wayside.exits.insert(wayside.exits.end(), blocked.begin(), blocked.end());
    journey = Journey{onward, back, wayside};
    cameFrom = from;
    lastText = "You stop.";
}

std::vector<std::string> Story::namesOf(const std::string& from, const std::string& to) const {
    const auto& directions = knownWords.language.directions;
    std::vector<std::string> names;
    for (const Exit& exit : allPlaces.at(from).exits) {
        if (exit.action.destination != to || !holds(exit.action.condition)) {
            continue;
        }
        for (const std::string& word : exit.words) {
            const bool compass = std::any_of(directions.begin(), directions.end(), [&](const auto& direction) {
                return std::find(direction.second.begin(), direction.second.end(), word) != direction.second.end();
            });
            if (!compass) {
                addOnce(names, word);
            }
        }
    }
    return names;
}

std::string Story::pathDescription(const std::string& from, const std::string& to) const {
    for (const auto& [start, end] : {std::pair{from, to}, std::pair{to, from}}) {
        for (const Exit& exit : allPlaces.at(start).exits) {
            if (exit.action.destination == end && !exit.description.empty()) {
                return exit.description;
            }
        }
    }
    return "You are on the path.";
}
