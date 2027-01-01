#include <algorithm>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iostream>
#include <set>
#include <stdexcept>
#include <string>
#include <vector>

#include "../src/Check.h"
#include "../src/Hud.h"
#include "../src/Scene.h"
#include "../src/StoryFile.h"

int main() {
    int failures = 0;
    auto check = [&](bool ok, const std::string& what) {
        if (!ok) {
            std::cerr << "FAILED: " << what << '\n';
            ++failures;
        }
    };
    const std::filesystem::path adventure = std::filesystem::path(ADVENTURES_DIR) / "first_campaign";
    const Character ash = loadCharacter(std::filesystem::path(CHARACTERS_DIR) / "ash.json");
    const Story beginning = loadStory(adventure, ash);
    Story fresh = beginning;
    fresh.perform(fresh.attempt("follow the path").action);

    const Level level = loadLevel(adventure, fresh.scene());
    check(misplacedPlaces(fresh, level).empty(), "every place lies on a waypoint pixel");

    for (const auto& [id, place] : fresh.places()) {
        for (const Variant& variant : place.description) {
            const int rows = Hud::descriptionRowsNeeded(variant.text);
            check(rows <= Hud::descriptionRows, id + " needs " + std::to_string(rows) + " rows");
        }
    }

    std::set<std::string> visited;
    std::set<std::string> seen;
    std::set<std::string> openingFlags;
    for (const auto& [id, place] : fresh.places()) {
        for (const Exit& exit : place.exits) {
            openingFlags.insert(exit.action.condition.all.begin(), exit.action.condition.all.end());
        }
    }
    std::function<void(const Story&, const std::set<std::string>&)> explore = [&](const Story& story, const std::set<std::string>& flags) {
        std::vector<Action> possible;
        auto tryAll = [&](const Reactions& verbs, const std::string& interactable) {
            for (const auto& [verb, reactions] : verbs) {
                for (const Action& reaction : reactions) {
                    if (const Attempt attempt = story.attempt(verb + ' ' + interactable + " at " + reaction.target); attempt.matched) {
                        possible.push_back(attempt.action);
                    }
                }
            }
        };
        tryAll(story.here().verbs, "");
        for (const std::vector<Presence>& presences : {story.here().interactables, story.vocabulary().everywhere}) {
            for (const Presence& presence : presences) {
                tryAll(story.vocabulary().interactables.at(presence.id).verbs, presence.id);
            }
        }
        for (const Presence& presence : story.here().items) {
            tryAll(story.items().at(presence.id).interactable.verbs, presence.id);
        }
        std::string state = story.here().title + story.description() + '|' + std::to_string(static_cast<int>(story.outcome()));
        for (const Exit& exit : story.here().exits) {
            tryAll(exit.way.verbs, exit.way.references.front().word);
            if (const Attempt attempt = story.attempt("go " + exit.way.references.front().word); attempt.matched) {
                possible.push_back(attempt.action);
            }
        }
        for (const Action& action : possible) {
            state += '|' + action.text + action.destination;
        }
        for (const std::string& flag : flags) {
            state += '|' + flag;
        }
        if (!seen.insert(state).second || story.outcome() != Outcome::Open) {
            return;
        }
        for (const auto& [id, place] : story.places()) {
            if (&place == &story.here()) {
                visited.insert(id);
            }
        }
        for (const Action& action : possible) {
            Story next = story;
            next.perform(action);
            std::set<std::string> known = flags;
            if (openingFlags.contains(action.flag)) {
                known.insert(action.flag);
            }
            explore(next, known);
        }
    };
    explore(beginning, {});
    check(visited.size() == fresh.places().size(), "every place can be visited");
    check(ambiguousWords(fresh).empty(), "every word of the campaign means one thing");
    check(mismatchedExits(fresh, level).empty(), "every exit of the campaign has a painted path and the other way round");
    check(unusedFlags(fresh).empty(), "every flag of the campaign is asked for");

    auto play = [&](Story story, const std::vector<std::string>& inputs) {
        for (const std::string& input : inputs) {
            const Attempt attempt = story.attempt(input);
            check(attempt.matched, "understands: " + input);
            story.perform(attempt.action);
        }
        return story;
    };
    auto leadsTo = [](const Story& story, const std::string& input) { return story.attempt(input).action.destination; };

    check(leadsTo(fresh, "go to the lake").empty(), "the way is unknown before the signpost is read");
    const Story read = play(fresh, {"read the signpost"});
    check(leadsTo(read, "go west") == "grove_fork" && leadsTo(read, "walk to the old forest") == "old_forest_bridge", "the signpost shows the ways");
    check(leadsTo(fresh, "go west") == "grove_fork" && leadsTo(fresh, "go north") == "old_forest_bridge", "directions are known without the signpost");
    check(!fresh.attempt("west").matched && !read.attempt("darklake").matched, "a word without a verb leads nowhere");
    check(leadsTo(read, "take the path to the darklake") == "grove_fork" && leadsTo(read, "take the route west") == "grove_fork" && !read.attempt("take the darklake").matched,
          "only a path can be taken");
    check(!read.attempt("eat the darklake").matched, "an exit does not know other verbs");
    const Attempt asked = fresh.attempt("follow the path");
    check(asked.action.destination.empty() && asked.action.text == "The path leads west and north. Which way?" && fresh.turns(asked.action) == 0, "a fork asks which way");
    check(leadsTo(fresh, "follow the path west") == "grove_fork", "a direction answers the fork");
    check(leadsTo(beginning, "go back").empty(), "at the start there is no way back");
    check(leadsTo(beginning, "follow the path") == "fork_southeast" && !beginning.attempt("read the signpost").matched, "the signpost comes into play once the hero reaches it");
    check(fresh.actionText() == "You reach a fork." && play(fresh, {"go west", "go back"}).actionText() == "You are back at the fork.", "coming back reads differently");
    check(leadsTo(fresh, "go back") == "path_southeast", "the hero can return to the start");
    const Story forest = play(fresh, {"go north"});
    check(leadsTo(forest, "go back") == "fork_southeast" && leadsTo(forest, "go west").empty(), "a direction belongs to its place");
    const Story trailEnd = play(fresh, {"go west", "go west", "go west", "go west", "follow the path west"});
    check(leadsTo(trailEnd, "follow the path") == "heath", "at the end of a path it leads back");
    check(leadsTo(play(fresh, {"go west", "go west", "go west", "go west", "go east"}), "go back") == "heath" && leadsTo(play(fresh, {"go west", "go west", "cross the bridge"}), "go back") == "bridge",
          "back is where the hero came from");
    check(leadsTo(play(fresh, {"go west", "go west", "go west", "go north", "go west", "climb the tree", "climb down"}), "go back") == "river_bend", "a detour off the paths does not change the way back");
    const Story crossing = play(forest, {"cross the bridge"});
    check(crossing.attempt("look north").action.text.starts_with("The path climbs") && crossing.attempt("look at the bridge").action.text.starts_with("Behind the bridge") &&
              leadsTo(crossing, "look north").empty(),
          "an exit can be looked at");
    check(crossing.attempt("examine the bridge").action.text == crossing.attempt("look at the bridge").action.text && !crossing.attempt("eat the bridge").matched,
          "an exit can be examined, but not eaten");
    check(forest.attempt("look north").action.text == "You see nothing special.", "an exit without a look shows nothing special");
    check(crossing.attempt("look at the path").action.text == "The path leads north and east. Which way?" &&
              crossing.attempt("look at the path to the east").action.text.starts_with("The path winds"),
          "looking at the path asks which one");
    const Story westGate = play(crossing, {"go north", "follow the path"});
    const Story southGate = play(crossing, {"go east"});
    check(play(crossing, {"go north"}).attempt("go southwest").action.text == "You are too afraid.", "the threatening path is blocked");
    check(leadsTo(westGate, "go through the gate").empty() && westGate.attempt("go east").action.text.starts_with("The gate is closed") &&
              southGate.attempt("go north").action.text.starts_with("The gate is closed"),
          "the gates are closed");
    check(westGate.attempt("enter the village").action.text.starts_with("The gate is closed") && westGate.attempt("open the gate").matched, "a blocked exit answers");
    check(leadsTo(westGate, "go back") == "old_forest_fork_top", "a blocked exit is not the way back");
    Story taking = read;
    taking.halt(read.attempt("take the path west").action);
    check(leadsTo(taking, "go on") == "grove_fork", "a path that was taken leads on");
    const Story grove = play(fresh, {"go west"});
    check(!grove.attempt("go to the clearing").matched && leadsTo(play(grove, {"look north"}), "go to the clearing") == "clearing", "the clearing has to be seen first");
    check(leadsTo(play(grove, {"go north", "go back"}), "go to the clearing") == "clearing", "who was at the clearing knows it");
    Story undecided = grove;
    undecided.halt(grove.attempt("go north").action);
    check(!play(undecided, {"go back", "go east", "go west"}).attempt("go to the clearing").matched, "turning around on the way does not show the clearing");
    Story paused = read;
    paused.halt(read.attempt("go west").action);
    for (const std::string onward : {"go on", "continue", "keep going", "go further", "travel on", "follow the path", "go to the darklake"}) {
        check(leadsTo(paused, onward) == "grove_fork", "on the way this leads on: " + onward);
    }
    check(leadsTo(paused, "go back") == "fork_southeast" && leadsTo(paused, "move back") == "fork_southeast", "on the way the hero can turn around");
    check(!paused.attempt("go west").matched && !paused.attempt("west").matched && !paused.attempt("go east").matched, "on the way there are no directions");
    check(!paused.attempt("read the signpost").matched && paused.attempt("eat bread").matched, "on the way there is only what is everywhere");
    check(leadsTo(play(paused, {"eat bread"}), "go on") == "grove_fork", "a rest does not end the journey");
    check(leadsTo(play(paused, {"go on"}), "go back") == "fork_southeast" && play(paused, {"go back"}).actionText() == "You are back at the fork.", "both ends can be reached");
    Story turned = paused;
    turned.halt(paused.attempt("go back").action);
    check(leadsTo(turned, "go on") == "fork_southeast" && leadsTo(turned, "go back") == "grove_fork", "after turning around the goal is the other end");
    check(!read.attempt("pick up the knife").matched && !read.attempt("look at the scratches").matched, "nobody knows of the knife or the scratches yet");
    check(read.attempt("pick up the knife").action.text == "You have no use for that.", "an unknown word is not taken for something else");
    const Story inspected = play(read, {"inspect the sign", "examine the scratches", "look at the knife"});
    check(play(read, {"look at the sign"}).attempt("take the knife").matched == false && play(read, {"take a closer look at the sign"}).attempt("take the knife").matched,
          "only examining the sign uncovers the knife");
    check(read.attempt("take a look at the sign").verb == "look" && read.attempt("look at the sign").action.text != read.attempt("examine the sign").action.text, "looking is not examining");
    check(read.attempt("glance at the signpost").matched && read.attempt("investigate the signpost").action.text == read.attempt("look at the signpost").action.text,
          "examining falls back to looking");
    check(!inspected.carried().contains("old_butter_knife") && inspected.takingOf("old_butter_knife"), "looking at an item does not take it");
    check(play(read, {"pick up the sign"}).attempt("take the knife").matched, "picking up the sign uncovers the knife too");
    const Story armed = play(inspected, {"take the old butter knife"});
    check(armed.carried().contains("old_butter_knife") && !armed.takingOf("old_butter_knife"), "the knife can be taken once");
    check(armed.items().at("old_butter_knife").keep && !armed.items().at("bread").keep, "only marked items may leave the adventure");
    check(armed.attempt("look at my knife").action.shownItem == "old_butter_knife", "a carried item can be looked at");

    const Story bridge = play(read, {"go to the darklake", "go to the darklake"});
    check(bridge.actionText() == "You reach the old bridge." && play(bridge, {"look at the bridge", "take the coins", "follow the coins"}).actionText().starts_with("Again"),
          "a place greets the hero unless the way there has its own text");
    check(!bridge.attempt("take the coins").matched, "the coins are hidden at first");
    const Story grabbed = play(bridge, {"look at the bridge", "reach into the water"});
    const Story rich = play(grabbed, {"follow the coins"});
    Story resting = grabbed;
    resting.halt(grabbed.attempt("follow the coins").action);
    check(resting.hero().gold == ash.gold + 3 && play(resting, {"go on"}).hero().gold == ash.gold + 12, "the coins are found on arrival");
    Story wavering = resting;
    wavering.halt(resting.attempt("go back").action);
    check(play(wavering, {"go back"}).hero().gold == ash.gold + 12, "turning twice does not lose the coins");
    check(rich.hero().gold == ash.gold + 12, "the trail holds twelve coins");
    check(play(grabbed, {"go to the lake", "go to the lake", "go to the lake"}).hero().gold == ash.gold + 3, "only following the coins collects them");
    check(play(bridge, {"go to the lake", "go to the lake", "go to the lake"}).hero().gold == ash.gold, "without the first coins nobody sees the trail");

    const Story warned = play(rich, {"Throw a stone into the water"});
    check(leadsTo(warned, "Jump into the lake").empty(), "the shadow keeps the hero out");
    check(warned.attempt("look at the shadow").matched && !rich.attempt("look at the shadow").matched, "the shadow is there once seen");
    check(rich.attempt("TOSS some pebbles into the lake!").interactable == "stones", "synonyms, case, plurals and fillers; the first thing counts");
    check(rich.attempt("throw a stone").matched && rich.attempt("throw a stone").action.flag.empty(), "a stone thrown nowhere wakes nothing");
    check(rich.attempt("throw a stone into the lake").action.flag == "saw_shadow", "a stone thrown at its target does");
    check(rich.attempt("throw the stick into the lake").action.flag.empty(), "a stick does not wake the shadow");
    check(leadsTo(rich, "go for a swim") == "dive_1" && leadsTo(rich, "swim") == "dive_1", "the verb that fits counts, and the only fitting thing");
    check(leadsTo(rich, "jump").empty() && !leadsTo(rich, "jump into the lake").empty(), "hopping is not jumping into the lake");
    check(rich.attempt("look").matched && rich.attempt("look around").interactable.empty() && rich.attempt("look at the tree").interactable == "dead_tree_lake",
          "looking around is not looking at something");
    check(rich.attempt("go and climb the tree").interactable == "dead_tree_lake", "go does not hide the verb that is meant");
    check(rich.attempt("go climb the mountain").verb == "climb", "the last verb answers when nothing fits");
    check(rich.attempt("climb the mountain").action.text == "You find no hold.", "a verb answers for things that do not know it");
    check(rich.attempt("What is the capital of Italy?").action.text == "Nothing happens.", "nonsense gets the fallback");
    check(rich.turns(rich.attempt("sing").action) == 0, "a failed attempt costs no turn");

    const Story wet = play(rich, {"Jump into the lake", "Swim up"});
    check(leadsTo(wet, "Jump into the lake") == "dive_1", "without the shadow the hero may dive again");
    check(wet.statuses() == std::vector<std::string>{"Wet"}, "diving makes wet");
    check(wet.turns(wet.attempt("dry my wet clothes").action) == 3, "drying takes three turns in the sun");
    const Story treetop = play(wet, {"climb the tree"});
    check(leadsTo(treetop, "climb down") == "lake" && leadsTo(treetop, "go back") == "lake", "the hero gets down from the tree");
    check(leadsTo(treetop, "climb up").empty(), "climbing up is not climbing down");
    check(!treetop.attempt("dry clothes").matched, "nobody dries on a tree");
    check(!play(treetop, {"climb down"}).attempt("go west").matched && leadsTo(play(treetop, {"look around", "climb down"}), "go west") == "lake_west_shore",
          "the way to the west shore opens once it was seen from the tree");
    auto shoreSymbol = [](const Story& story) { return story.symbolOf(story.places().at("lake_west_shore"))->glyph; };
    const Story spotted = play(treetop, {"look around", "climb down"});
    check(shoreSymbol(treetop) == "." && shoreSymbol(spotted) == "?" && shoreSymbol(play(spotted, {"go west", "go back"})) == "☼", "the symbol of the west shore follows what the hero knows");
    const Story dry = play(wet, {"go back to the bridge", "dry"});
    check(dry.statuses().empty() && !dry.attempt("dry").matched, "drying works anywhere on land and removes the status");
    const Story diving = play(rich, {"Jump into the lake"});
    check(!diving.attempt("dry").matched, "nobody dries under water");
    check(leadsTo(diving, "dive deeper") == "dive_2" && leadsTo(diving, "swim") == "lake", "under water it goes up or down");
    const Story scared = play(diving, {"sink", "swim to the surface"});
    check(leadsTo(scared, "Jump into the lake").empty() && scared.attempt("look at the shadow").matched, "the dive reveals the shadow");
    check(play(diving, {"sink", "sink deeper", "sink"}).outcome() == Outcome::Lost, "sinking on ends the story");

    const Story fed = play(fresh, {"eat some bread"});
    check(fresh.carried().at("bread") == 2 && fed.carried().at("bread") == 1, "eating uses up one bread");
    const Story hungry = play(fed, {"eat"});
    check(!hungry.carried().contains("bread") && !hungry.attempt("eat bread").matched, "what is used up is gone");
    check(play(fresh, {"drink"}).carried().at("water_bottle") == 1, "drinking uses up one bottle");
    check(fresh.attempt("look at the linen shirt").interactable == "linen_shirt", "carried items can be named");

    const Kind ground{".", Color(7), "", "", true, false, Role::Ground};
    const Kind start{"@", Color(7), "", "", false, false, Role::Start};
    const Kind waypoint{":", Color(7), "", "", true, false, Role::Waypoint};
    const Kind wall{"#", Color(7)};
    const Level corridor(5, {ground, start, waypoint, wall}, {1, 0, 2, 3, 2});
    auto storyAt = [](std::vector<Position> positions) {
        std::map<std::string, Place> places;
        for (const Position& position : positions) {
            places["p" + std::to_string(position.x)] = {"P", {{{}, "x"}}, position, {}, {}, {}, {}};
        }
        return Story("corridor", Weather::Sunny, places, places.begin()->first);
    };
    check(misplacedPlaces(storyAt({{0, 0}, {2, 0}}), corridor).empty(), "the start and waypoint pixels are fine");
    check(misplacedPlaces(storyAt({{1, 0}}), corridor).size() == 1, "a place without a waypoint pixel is reported");
    check(misplacedPlaces(storyAt({{4, 0}}), corridor).empty(), "a place behind a wall is fine");
    check(unusedWaypoints(fresh, level).empty(), "every waypoint pixel of the campaign has a place");
    check(unusedWaypoints(storyAt({{2, 0}}), corridor).size() == 1, "a waypoint pixel without a place is reported");
    check(unusedWaypoints(storyAt({{2, 0}, {4, 0}}), corridor).empty(), "used waypoint pixels are fine");

    auto offeredAt = [](const std::string& place, std::vector<std::string> whitelist, std::vector<std::string> blacklist, Weather weather = Weather::Sunny) {
        Action hide;
        hide.whitelist = std::move(whitelist);
        hide.blacklist = std::move(blacklist);
        hide.turns = {{Weather::Sunny, 1}};
        const std::map<std::string, Place> shelters{{"cave", {"C", {{{}, "x"}}, {}, {"sheltered", "dark"}, {}, {}, {}}}, {"field", {"F", {{{}, "x"}}, {}, {}, {}, {}, {}}}};
        const Vocabulary words{{{}, {{"hide", {}}}}, {}, {{"spot", {{}, {{"hide", {hide}}}}}}, "", {{"spot", {}}}};
        return Story("m", weather, shelters, place, words).attempt("hide").matched;
    };
    check(offeredAt("cave", {}, {}) && offeredAt("field", {}, {}), "an action without lists is offered everywhere");
    check(offeredAt("cave", {"sheltered"}, {}) && !offeredAt("field", {"sheltered"}, {}), "whitelist limits an action to tagged places");
    check(!offeredAt("cave", {}, {"dark"}) && offeredAt("field", {}, {"dark"}), "blacklist keeps an action away from tagged places");
    check(!offeredAt("cave", {}, {}, Weather::Rainy), "a weather without turns rules the action out");

    const std::filesystem::path draft = std::filesystem::temp_directory_path() / "story_test_draft";
    std::filesystem::create_directories(draft);
    std::ofstream(draft / "story.json") << R"({"version":1,"scene":"m","start":"a"})";
    auto rejects = [&](const std::string& action, const std::string& message) {
        std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","verbs":{"go":)" + action + "}}}";
        try {
            loadStory(draft);
        } catch (const std::runtime_error& error) {
            return std::string(error.what()).find(message) != std::string::npos;
        }
        return false;
    };
    check(rejects(R"({"goto":"b"})", "unknown place \"b\""), "names an unknown destination");
    check(rejects(R"({"evnt":"y"})", "unknown field \"evnt\""), "names a mistyped field");
    check(rejects(R"({"win":true,"lost":true})", "both"), "an action cannot win and lose");
    std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","verbs":{"climb":{"win":true},"go":{}}}})";
    Story race = loadStory(draft);
    race.perform(race.attempt("go").action);
    check(race.outcome() == Outcome::Open, "win and lost are false by default");
    race.perform(race.attempt("climb").action);
    check(race.outcome() == Outcome::Won, "a win ends the story");
    std::ofstream(draft / "places.json")
        << R"({"a":{"title":"A","description":[{"if":"opened","text":"open"},"closed"],"verbs":{"go":{"setFlag":"opened"}}}})";
    Story gate = loadStory(draft);
    check(gate.description() == "closed", "the entry without a condition is the normal case");
    gate.perform(gate.attempt("go").action);
    check(gate.description() == "open", "a flag changes the description at once");
    std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":[{"if":"visited","text":"x"}]}})";
    try {
        loadStory(draft);
        check(false, "a description without a normal case is reported");
    } catch (const std::runtime_error& error) {
        check(std::string(error.what()).find("without a condition") != std::string::npos, "a description without a normal case is reported");
    }
    check(rejects(R"({"if":"y"})", "no action sets this flag"), "names a flag nobody sets");
    for (const std::string wrong : {R"({"references":"b","goto":"a"})", R"({"references":[{"references":["b"],"if":"visited"}],"goto":"a"})", R"({"references":["b"],"goto":"a","verbs":{}})"}) {
        std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","exits":[)" + wrong + "]}}";
        bool refused = false;
        try {
            loadStory(draft);
        } catch (const std::runtime_error&) {
            refused = true;
        }
        check(refused, "a wrong exit is reported: " + wrong);
    }
    std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","items":["y"]}})";
    try {
        loadStory(draft);
        check(false, "an unknown item at a place is reported");
    } catch (const std::runtime_error& error) {
        check(std::string(error.what()).find("unknown item \"y\"") != std::string::npos, "an unknown item at a place is reported");
    }
    check(rejects(R"({"blacklist":"y"})", "asks for the tag \"y\""), "names a tag no place has");
    auto acceptsSymbol = [&](const std::string& fields) {
        std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","tags":[],)" + fields + "}}";
        try {
            return !loadStory(draft).here().symbols.empty();
        } catch (const std::runtime_error&) {
            return false;
        }
    };
    check(acceptsSymbol(R"("at":[0,0],"symbol":{"glyph":"|","color":"#ffd75f"})"), "a place on the map has a symbol");
    check(!acceptsSymbol(R"("at":[0,0])") && !acceptsSymbol(R"("at":[0,0],"symbol":[{"glyph":"|","if":"visited"}])"), "a place on the map needs a symbol that always holds");
    check(!acceptsSymbol(R"("at":[0,0],"symbol":{"glyph":"||"})") && !acceptsSymbol(R"("symbol":{"glyph":"|"})"), "a symbol is one character on the map");
    std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","journal":"Home."},"b":{"title":"B","description":"x"}})";
    check(loadStory(draft).journal() == std::vector<std::string>{"Home."}, "a place can write into the journal");
    std::ofstream(draft / "places.json") << R"({"a":{"title":"A","description":"x","verbs":{"go":{"setFlag":"went"}}}})";
    check(unusedFlags(loadStory(draft)).size() == 1, "a flag nothing asks for is reported");
    const Vocabulary twins{{{}, {{"look", {"see"}}}}, {}, {{"tree", {{Reference{"wood", {}}}, {}}}, {"bench", {{Reference{"wood", {}}}, {}}}}, "", {}};
    const std::map<std::string, Place> park{{"a", {"A", {{{}, "x"}}, {}, {}, {}, {{"tree", {}}, {"bench", {}}}, {}}}};
    check(ambiguousWords(Story("m", Weather::Sunny, park, "a", twins)).size() == 1, "a word for two things at one place is reported");
    std::filesystem::remove_all(draft);

    const std::filesystem::path campaign = std::filesystem::temp_directory_path() / "story_test_campaign";
    std::filesystem::create_directories(campaign);
    std::filesystem::create_directories(campaign / "language");
    std::ofstream(campaign / "language" / "english.json")
        << R"({"fillers":["please"],"verbs":{"enchant":["bewitch"],"eat":["munch"],"!climb":["ascend"]}})";
    std::ofstream(campaign / "items.json") << R"({"key":{"label":"Rusty Key","glyph":"k","description":"d","verbs":{"enchant":{"win":true}}}})";
    std::ofstream(campaign / "story.json") << R"({"version":1,"scene":"m","start":"a"})";
    std::ofstream(campaign / "interactables.json") << R"({"box":{"verbs":{"take":{"addItem":"key"}}}})";
    std::ofstream(campaign / "places.json") << R"({"a":{"title":"A","description":"x","interactables":["box"]}})";
    Story quest = loadStory(campaign);
    check(!quest.attempt("bewitch the rusty key").matched, "an item that is not carried cannot be used");
    check(quest.takingOf("key").has_value(), "an item behind a verb can be taken from its window");
    quest.perform(quest.attempt("take the box").action);
    check(quest.attempt("bewitch the rusty key").action.outcome == Outcome::Won, "an adventure brings its own items and verbs");
    check(quest.attempt("munch").verb == "eat" && quest.attempt("devour").verb == "eat", "a list adds to the synonyms of the engine");
    check(quest.attempt("ascend").verb == "climb" && quest.attempt("scale").verb.empty(), "an exclamation mark replaces the synonyms");
    std::ofstream(campaign / "hero.json")
        << R"({"name":"H","class":"C","level":1,"xp":0,"hp":1,"maxHp":1,"mp":1,"maxMp":1,"strength":1,"dexterity":1,"intelligence":1,"speed":1,"gold":0,)"
        << R"("items":{"key":{"label":"Own Key","glyph":"k","description":"d"}}})";
    try {
        loadStory(campaign, loadCharacter(campaign / "hero.json"));
        check(false, "an item key used twice is reported");
    } catch (const std::runtime_error& error) {
        check(std::string(error.what()).find("\"key\"") != std::string::npos, "an item key used twice is reported");
    }
    std::ofstream(campaign / "items.json") << R"({"key":{"label":"Key","glyph":"k","description":"d","slot":"Tail"}})";
    try {
        loadStory(campaign);
        check(false, "an unknown slot is reported");
    } catch (const std::runtime_error& error) {
        check(std::string(error.what()).find("unknown slot \"Tail\"") != std::string::npos, "an unknown slot is reported");
    }
    std::filesystem::remove_all(campaign);
    return failures;
}
