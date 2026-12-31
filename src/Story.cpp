#include "Story.h"

#include <algorithm>
#include <stdexcept>
#include <utility>

namespace {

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
    std::set<std::string> learnable;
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
        checkPresences(place.things, "place \"" + id + "\"");
        checkVerbs(place.verbs, "place \"" + id + "\"");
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
    return condition.holds(known);
}

bool Story::offers(const Action& action) const {
    const std::vector<std::string>& tags = here().tags;
    auto tagged = [&](const std::string& tag) { return std::find(tags.begin(), tags.end(), tag) != tags.end(); };
    bool allowedHere = action.whitelist.empty() || std::any_of(action.whitelist.begin(), action.whitelist.end(), tagged);
    bool forbiddenHere = std::any_of(action.blacklist.begin(), action.blacklist.end(), tagged);
    const bool affordable = action.lostItem.empty() || carried().contains(action.lostItem);
    return allowedHere && !forbiddenHere && affordable && action.turns.contains(currentWeather) && holds(action.condition);
}

std::map<std::string, Thing> Story::presentThings() const {
    std::map<std::string, Thing> present;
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
    const std::vector<std::string> named = language.mentioned(said, thingNames).ids;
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
        current = action.destination;
        addOnce(insights, here().journal);
        if (lastText.empty()) {
            lastText = here().arrival;
        }
    }
}
