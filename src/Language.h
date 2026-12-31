#pragma once

#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

struct Mentions {
    std::vector<std::string> ids;
    std::vector<std::string> unknown;
};

struct Language {
    std::set<std::string> fillers;
    std::map<std::string, std::vector<std::string>> verbs;
    std::vector<std::string> back;
    std::vector<std::string> path;
    std::map<std::string, std::vector<std::string>> directions;

    std::vector<std::string> words(std::string_view text) const;
    Mentions mentioned(const std::vector<std::string>& input,
                       const std::map<std::string, std::vector<std::string>>& synonyms) const;
};
