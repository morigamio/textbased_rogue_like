#include "Language.h"

#include <algorithm>
#include <cctype>
#include <cstddef>

namespace {

std::string singular(const std::string& word) {
    return word.size() > 3 && word.back() == 's' ? word.substr(0, word.size() - 1) : word;
}

}

std::vector<std::string> Language::words(std::string_view text) const {
    std::vector<std::string> result;
    std::string word;
    auto finishWord = [&] {
        if (!word.empty() && !fillers.contains(word)) {
            result.push_back(singular(word));
        }
        word.clear();
    };
    for (unsigned char character : text) {
        if (std::isalnum(character)) {
            word += static_cast<char>(std::tolower(character));
        } else {
            finishWord();
        }
    }
    finishWord();
    return result;
}

Mentions Language::mentioned(const std::vector<std::string>& input,
                             const std::map<std::string, std::vector<std::string>>& synonyms) const {
    Mentions result;
    for (auto position = input.begin(); position != input.end();) {
        std::string best;
        std::ptrdiff_t longest = 0;
        auto consider = [&](const std::string& id, const std::string& name) {
            const std::vector<std::string> phrase = words(name);
            const auto length = static_cast<std::ptrdiff_t>(phrase.size());
            if (length > longest && length <= input.end() - position && std::equal(phrase.begin(), phrase.end(), position)) {
                best = id;
                longest = length;
            }
        };
        for (const auto& [id, names] : synonyms) {
            consider(id, id);
            for (const std::string& name : names) {
                consider(id, name);
            }
        }
        if (longest > 0) {
            result.ids.push_back(best);
        } else {
            result.unknown.push_back(*position);
        }
        position += std::max<std::ptrdiff_t>(longest, 1);
    }
    return result;
}
