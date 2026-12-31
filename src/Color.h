#pragma once

#include <cstdint>
#include <string>

class Color {
public:
    constexpr Color(std::uint8_t paletteIndex) : red(paletteIndex) {}
    constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue) : exact(true), red(red), green(green), blue(blue) {}

    bool operator==(const Color&) const = default;

    std::string code() const {
        if (!exact) {
            return "5;" + std::to_string(red);
        }
        return "2;" + std::to_string(red) + ';' + std::to_string(green) + ';' + std::to_string(blue);
    }

private:
    bool exact = false;
    std::uint8_t red;
    std::uint8_t green = 0;
    std::uint8_t blue = 0;
};
