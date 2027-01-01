#pragma once

#include <cstdint>
#include <stdexcept>
#include <string>

class Color {
public:
    constexpr Color(std::uint8_t paletteIndex) : red(paletteIndex) {}
    constexpr Color(std::uint8_t red, std::uint8_t green, std::uint8_t blue) : exact(true), red(red), green(green), blue(blue) {}

    static Color parse(const std::string& text) {
        if (text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdef", 1) != std::string::npos) {
            throw std::runtime_error("\"" + text + "\" is not a colour like #1e3b69");
        }
        const unsigned long value = std::stoul(text.substr(1), nullptr, 16);
        return {static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
    }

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
