#include "Story.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

const std::string pathId = "path";
const std::string visitedFlag = "visited";

Interactable wayOut(const Exit& exit) {
    Action taken = exit.action;
    taken.target = pathId;
    Interactable way = exit.way;
    way.verbs["go"] = {exit.action};
    way.verbs["take"] = {taken};
    return way;
}

std::vector<Reference> unconditional(const std::vector<std::string>& words) {
    std::vector<Reference> references;
    for (const std::string& word : words) {
        references.push_back({word, {}});
    }
    return references;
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
    std::map<std::string, Interactable> everything = knownWords.interactables;
    for (const auto& [id, item] : knownItems) {
        learnable.insert(id);
        if (!everything.emplace(id, item.interactable).second) {
            throw std::runtime_error("\"" + id + "\" is both an interactable and an item");
        }
    }
    for (const auto& [id, interactable] : everything) {
        for (const auto& [verb, actions] : interactable.verbs) {
            learnFrom(actions);
        }
    }
    for (const auto& [id, place] : allPlaces) {
        for (const auto& [verb, actions] : place.verbs) {
            learnFrom(actions);
        }
        for (const Exit& exit : place.exits) {
            learnFrom({exit.action});
            for (const auto& [verb, actions] : exit.way.verbs) {
                learnFrom(actions);
            }
        }
        for (const Variant& variant : place.arrival) {
            learnable.insert(variant.flag);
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
    auto checkInteractable = [&](const Interactable& interactable, const std::string& owner) {
        for (const Reference& reference : interactable.references) {
            checkFlags(reference.condition, owner);
        }
        checkVerbs(interactable.verbs, owner);
    };
    auto checkPresences = [&](const std::vector<Presence>& presences, const std::string& where) {
        for (const Presence& presence : presences) {
            checkFlags(presence.condition, where);
            if (!knownWords.interactables.contains(presence.id)) {
                throw std::runtime_error(where + " has the unknown interactable \"" + presence.id + "\"");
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
        for (const Symbol& symbol : place.symbols) {
            checkFlags(symbol.condition, "place \"" + id + "\"");
        }
        checkPresences(place.interactables, "place \"" + id + "\"");
        for (const Presence& presence : place.items) {
            checkFlags(presence.condition, "place \"" + id + "\"");
            checkItem(presence.id, "place \"" + id + "\"");
        }
        checkVerbs(place.verbs, "place \"" + id + "\"");
        for (const Exit& exit : place.exits) {
            const std::string where = "place \"" + id + "\", exit \"" + exit.way.references.front().word + "\"";
            checkActions({exit.action}, where);
            checkInteractable(exit.way, where);
        }
    }
    addOnce(insights, here().journal);
    checkPresences(knownWords.everywhere, "\"interactables\" in story.json");
    for (const auto& [id, interactable] : everything) {
        checkInteractable(interactable, "interactable \"" + id + "\"");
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

std::vector<std::string> Story::wordsOf(const std::vector<Reference>& references) const {
    std::vector<std::string> words;
    for (const Reference& reference : references) {
        if (holds(reference.condition)) {
            words.push_back(reference.word);
        }
    }
    return words;
}

const Variant* Story::fitting(const std::vector<Variant>& variants) const {
    const auto variant = std::find_if(variants.begin(), variants.end(), [&](const Variant& candidate) { return holds(candidate.condition); });
    return variant == variants.end() ? nullptr : &*variant;
}

const Symbol* Story::symbolOf(const Place& place) const {
    const auto symbol = std::find_if(place.symbols.begin(), place.symbols.end(), [&](const Symbol& candidate) { return holds(candidate.condition); });
    return symbol == place.symbols.end() ? nullptr : &*symbol;
}

bool Story::offers(const Action& action) const {
    const std::vector<std::string>& tags = here().tags;
    auto tagged = [&](const std::string& tag) { return std::find(tags.begin(), tags.end(), tag) != tags.end(); };
    bool allowedHere = action.whitelist.empty() || std::any_of(action.whitelist.begin(), action.whitelist.end(), tagged);
    bool forbiddenHere = std::any_of(action.blacklist.begin(), action.blacklist.end(), tagged);
    const bool affordable = action.lostItem.empty() || carried().contains(action.lostItem);
    return allowedHere && !forbiddenHere && affordable && action.turns.contains(currentWeather) && holds(action.condition);
}

std::map<std::string, Interactable> Story::waysOut() const {
    std::map<std::string, Interactable> ways;
    std::set<std::vector<std::string>> taken;
    for (std::size_t i = 0; i < here().exits.size(); ++i) {
        const Exit& exit = here().exits[i];
        if (!offers(exit.action) || (!taken.insert(wordsOf(exit.way.references)).second && !journey)) {
            continue;
        }
        Interactable way = wayOut(exit);
        if (!cameFrom.empty() && exit.action.destination == cameFrom) {
            const std::vector<Reference> back = unconditional(knownWords.language.back);
            way.references.insert(way.references.end(), back.begin(), back.end());
        }
        ways["exit " + std::to_string(i)] = std::move(way);
    }
    return ways;
}

Exit Story::followPath() const {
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
        return ways.front();
    }
    Action question;
    question.turns = {{currentWeather, 0}};
    question.text = "The path leads ";
    for (std::size_t i = 0; i < ways.size(); ++i) {
        question.text += (i == 0 ? "" : i + 1 == ways.size() ? " and " : ", ") + ways[i].way.references.front().word;
    }
    question.text += ". Which way?";
    return {{{}, {{"look", {question}}, {"examine", {question}}}}, question, ""};
}

std::map<std::string, Interactable> Story::presentInteractables() const {
    std::map<std::string, Interactable> present = waysOut();
    if (!present.empty()) {
        present[pathId] = wayOut(followPath());
        present[pathId].references = unconditional(knownWords.language.path);
    }
    for (const std::vector<Presence>& presences : {here().interactables, knownWords.everywhere}) {
        for (const Presence& presence : presences) {
            if (holds(presence.condition)) {
                present[presence.id] = knownWords.interactables.at(presence.id);
            }
        }
    }
    auto addItem = [&](const std::string& id) {
        const Item& item = items().at(id);
        present[id] = item.interactable;
        present[id].references.push_back({item.label, {}});
    };
    for (const Presence& presence : here().items) {
        if (holds(presence.condition)) {
            addItem(presence.id);
        }
    }
    for (const auto& [id, count] : carried()) {
        addItem(id);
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
    const std::map<std::string, Interactable> present = presentInteractables();
    std::map<std::string, std::vector<std::string>> references;
    for (const auto& [id, interactable] : present) {
        references[id] = wordsOf(interactable.references);
    }
    const Mentions spoken = language.mentioned(said, language.verbs);
    const std::vector<std::string>& verbs = spoken.ids;
    const Mentions interactables = language.mentioned(said, references);
    std::vector<std::string> named = interactables.ids;
    std::stable_partition(named.begin(), named.end(), [](const std::string& id) { return id != pathId; });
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
        for (const auto& [id, interactable] : present) {
            if (const Action* action = reaction(interactable.verbs, verb, named)) {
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
    std::map<std::string, Interactable> sources = presentInteractables();
    sources[""].verbs = here().verbs;
    for (const auto& [id, interactable] : sources) {
        for (const auto& [verb, reactions] : interactable.verbs) {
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
        if (const Variant* arrival = fitting(here().arrival)) {
            if (lastText.empty()) {
                lastText = arrival->text;
            }
            if (!arrival->flag.empty()) {
                flags.insert(arrival->flag);
            }
        }
    }
}

const std::string& Story::originId(const Action& travel) const {
    if (!journey) {
        return current;
    }
    return travel.destination == journey->onward.destination ? journey->back.destination : journey->onward.destination;
}

void Story::halt(const Action& travel) {
    const std::string from = originId(travel);
    const std::string to = travel.destination;
    Action onward = travel;
    onward.condition = {};
    onward.target.clear();
    onward.whitelist.clear();
    onward.blacklist.clear();
    Action back;
    back.destination = from;
    back.turns = {{currentWeather, 1}};
    if (journey) {
        back = journey->onward.destination == from ? journey->onward : journey->back;
    }
    const Exit ahead{{unconditional(namesOf(from, to)), {}}, onward, ""};
    const Exit behind{{unconditional(namesOf(to, from)), {}}, back, ""};
    Place wayside;
    wayside.title = "On the Path";
    wayside.description = {{{}, pathDescription(from, to)}};
    wayside.verbs["go"] = {onward};
    wayside.exits = {ahead, behind};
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
        for (const std::string& word : wordsOf(exit.way.references)) {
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
