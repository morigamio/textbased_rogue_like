#include "Check.h"

#include <algorithm>
#include <map>
#include <set>

#include "Routes.h"

namespace {

std::string cell(Position position) {
    return '[' + std::to_string(position.x) + ", " + std::to_string(position.y) + ']';
}

std::vector<std::string> alwaysKnown(const std::vector<Reference>& references) {
    std::vector<std::string> words;
    for (const Reference& reference : references) {
        if (reference.condition.all.empty() && reference.condition.none.empty()) {
            words.push_back(reference.word);
        }
    }
    return words;
}

class Dictionary {
public:
    Dictionary(const Language& language, std::string where) : language(language), where(std::move(where)) {}

    void add(const std::string& id, std::vector<std::string> names) {
        names.push_back(id);
        for (const std::string& name : names) {
            const auto [entry, added] = owners.emplace(language.words(name), id);
            if (!added && entry->second != id) {
                problems.push_back(where + "\"" + name + "\" means both \"" + entry->second + "\" and \"" + id + "\"");
            }
        }
    }

    const std::vector<std::string>& conflicts() const { return problems; }

private:
    const Language& language;
    std::string where;
    std::map<std::vector<std::string>, std::string> owners;
    std::vector<std::string> problems;
};

}

std::vector<std::string> ambiguousWords(const Story& story) {
    const Language& language = story.vocabulary().language;
    Dictionary verbs(language, "");
    for (const auto& [id, synonyms] : language.verbs) {
        verbs.add(id, synonyms);
    }
    std::vector<std::string> problems = verbs.conflicts();
    for (const auto& [id, place] : story.places()) {
        Dictionary interactables(language, "at the place \"" + id + "\" ");
        std::vector<Presence> presences = place.interactables;
        presences.insert(presences.end(), story.vocabulary().everywhere.begin(), story.vocabulary().everywhere.end());
        for (const Presence& presence : presences) {
            if (presence.condition.all.empty() && presence.condition.none.empty()) {
                interactables.add(presence.id, alwaysKnown(story.vocabulary().interactables.at(presence.id).references));
            }
        }
        for (std::size_t i = 0; i < place.exits.size(); ++i) {
            const Exit& exit = place.exits[i];
            if (exit.action.condition.all.empty() && exit.action.condition.none.empty()) {
                interactables.add("exit " + std::to_string(i), alwaysKnown(exit.way.references));
            }
        }
        for (const auto& [item, description] : story.items()) {
            interactables.add(item, alwaysKnown(description.interactable.references));
        }
        problems.insert(problems.end(), interactables.conflicts().begin(), interactables.conflicts().end());
    }
    return problems;
}

std::vector<std::string> misplacedPlaces(const Story& story, const Level& level) {
    std::vector<std::string> problems;
    const Position start = level.player().position;
    for (const auto& [id, place] : story.places()) {
        if (!place.position) {
            continue;
        }
        const Position at = *place.position;
        if (at != start && !(level.contains(at) && level.at(at).role == Role::Waypoint)) {
            problems.push_back("place \"" + id + "\" is at " + cell(at) + ", but the scene \"" + story.scene() + "\" has no waypoint pixel there");
        }
    }
    return problems;
}

std::vector<std::string> unusedFlags(const Story& story) {
    std::set<std::string> set;
    std::set<std::string> asked;
    auto ask = [&](const Condition& condition) {
        asked.insert(condition.all.begin(), condition.all.end());
        asked.insert(condition.none.begin(), condition.none.end());
    };
    auto visitAction = [&](const Action& action) {
        ask(action.condition);
        set.insert(action.flag);
    };
    auto visit = [&](const Reactions& verbs) {
        for (const auto& [verb, actions] : verbs) {
            for (const Action& action : actions) {
                visitAction(action);
            }
        }
    };
    auto visitInteractable = [&](const Interactable& interactable) {
        for (const Reference& reference : interactable.references) {
            ask(reference.condition);
        }
        visit(interactable.verbs);
    };
    for (const auto& [id, place] : story.places()) {
        for (const std::vector<Variant>& variants : {place.description, place.arrival}) {
            for (const Variant& variant : variants) {
                ask(variant.condition);
                set.insert(variant.flag);
            }
        }
        for (const Symbol& symbol : place.symbols) {
            ask(symbol.condition);
        }
        visit(place.verbs);
        for (const Exit& exit : place.exits) {
            visitAction(exit.action);
            visitInteractable(exit.way);
        }
        for (const std::vector<Presence>& presences : {place.interactables, place.items}) {
            for (const Presence& presence : presences) {
                ask(presence.condition);
            }
        }
    }
    for (const Presence& presence : story.vocabulary().everywhere) {
        ask(presence.condition);
    }
    for (const auto& [id, interactable] : story.vocabulary().interactables) {
        visitInteractable(interactable);
    }
    for (const auto& [id, item] : story.items()) {
        visitInteractable(item.interactable);
    }
    std::vector<std::string> problems;
    for (const std::string& flag : set) {
        if (!flag.empty() && !asked.contains(flag)) {
            problems.push_back("the flag \"" + flag + "\" is set, but nothing asks for it");
        }
    }
    return problems;
}

std::vector<std::string> unusedWaypoints(const Story& story, const Level& level) {
    std::vector<std::string> problems;
    for (int y = 0; y < level.height(); ++y) {
        for (int x = 0; x < level.width(); ++x) {
            const Position position{x, y};
            const bool used = std::any_of(story.places().begin(), story.places().end(),
                                          [&](const auto& entry) { return entry.second.position == position; });
            if (level.at(position).role == Role::Waypoint && !used) {
                problems.push_back("the waypoint pixel at " + cell(position) + " in the scene \"" + story.scene() + "\" has no place");
            }
        }
    }
    return problems;
}

std::vector<std::string> mismatchedExits(const Story& story, const Level& level) {
    std::vector<std::string> problems;
    for (const auto& [id, place] : story.places()) {
        if (!place.position) {
            continue;
        }
        const Routes routes(level, *place.position);
        for (const auto& [other, target] : story.places()) {
            if (other == id || !target.position) {
                continue;
            }
            const bool painted = !routes.path(*target.position).empty();
            const bool described = std::any_of(place.exits.begin(), place.exits.end(), [&](const Exit& exit) { return exit.action.destination == other; });
            if (described && !painted) {
                problems.push_back("the place \"" + id + "\" has an exit to \"" + other + "\", but no path is painted there");
            } else if (painted && !described) {
                problems.push_back("a path is painted from \"" + id + "\" to \"" + other + "\", but the place has no exit for it");
            }
        }
    }
    return problems;
}
