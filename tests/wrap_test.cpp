#include <iostream>
#include <string>
#include <vector>

#include "../src/Terminal.h"

int main() {
    int failures = 0;
    auto check = [&](bool ok, const char* what) {
        if (!ok) {
            std::cerr << "FAILED: " << what << '\n';
            ++failures;
        }
    };
    using Lines = std::vector<std::string>;
    check(wrap("aa bb cc", 5) == Lines{"aa bb", "cc"}, "breaks at width");
    check(wrap("", 5).empty(), "empty text has no lines");
    check(wrap("W  a river", 20) == Lines{"W  a river"}, "keeps double spaces");
    check(wrap("· ab cd", 4) == Lines{"· ab", "cd"}, "counts multi-byte glyphs as one");
    check(glyphs("a·█").size() == 3, "splits utf-8 into glyphs");
    return failures;
}
