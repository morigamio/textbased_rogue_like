#include "Check.h"

#include <algorithm>
#include <map>
#include <set>

namespace {

std::string cell(Position position) {
    return '[' + std::to_string(position.x) + ", " + std::to_string(position.y) + ']';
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
        Dictionary things(language, "at the place \"" + id + "\" ");
        std::vector<Presence> presences = place.things;
        presences.insert(presences.end(), story.vocabulary().everywhere.begin(), story.vocabulary().everywhere.end());
        for (const Presence& presence : presences) {
            if (presence.condition.all.empty() && presence.condition.none.empty()) {
                things.add(presence.thing, story.vocabulary().things.at(presence.thing).synonyms);
            }
        }
        for (const auto& [item, description] : story.items()) {
            things.add(item, description.thing.synonyms);
        }
        problems.insert(problems.end(), things.conflicts().begin(), things.conflicts().end());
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
    auto visit = [&](const Reactions& verbs) {
        for (const auto& [verb, actions] : verbs) {
            for (const Action& action : actions) {
                ask(action.condition);
                set.insert(action.flag);
            }
        }
    };
    for (const auto& [id, place] : story.places()) {
        visit(place.verbs);
        for (const Presence& presence : place.things) {
            ask(presence.condition);
        }
    }
    for (const Presence& presence : story.vocabulary().everywhere) {
        ask(presence.condition);
    }
    for (const auto& [id, thing] : story.vocabulary().things) {
        visit(thing.verbs);
    }
    for (const auto& [id, item] : story.items()) {
        visit(item.thing.verbs);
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
