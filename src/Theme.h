#pragma once

#include <cstdint>

struct Theme {
    std::uint8_t frame;
    std::uint8_t title;
    std::uint8_t text;
    std::uint8_t dim;
    std::uint8_t accent;
    std::uint8_t health;
    std::uint8_t mana;
    std::uint8_t experience;
    std::uint8_t warning;
    std::uint8_t overlayFrame;
    std::uint8_t overlayBackground;
    std::uint8_t selection;
};

inline constexpr Theme parchment{137, 222, 230, 101, 179, 167, 67, 143, 107, 222, 236, 94};
inline constexpr Theme night{60, 117, 252, 243, 81, 203, 75, 228, 114, 117, 17, 24};
inline constexpr Theme ember{88, 214, 223, 95, 208, 196, 69, 220, 76, 214, 52, 130};

inline constexpr Theme themes[] = {parchment, night, ember};
