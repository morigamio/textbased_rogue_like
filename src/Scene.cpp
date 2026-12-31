#include "Scene.h"

#include <cstdio>
#include <map>
#include <memory>
#include <stdexcept>
#include <vector>

#include "Json.h"

#define STB_IMAGE_IMPLEMENTATION
#define STBI_ONLY_PNG
#include <stb_image.h>

namespace {

Role roleOf(const std::string& name) {
    static const std::map<std::string, Role> roles = {
        {"tile", Role::Tile}, {"ground", Role::Ground}, {"start", Role::Start}, {"waypoint", Role::Waypoint}, {"path", Role::Path}, {"wanderer", Role::Wanderer}};
    auto role = roles.find(name);
    if (role == roles.end()) {
        throw std::runtime_error("unknown role \"" + name + "\"");
    }
    return role->second;
}

Color parseColor(const std::string& text) {
    if (text.size() != 7 || text[0] != '#' || text.find_first_not_of("0123456789abcdef", 1) != std::string::npos) {
        throw std::runtime_error("\"" + text + "\" is not a colour like #1e3b69");
    }
    const unsigned long value = std::stoul(text.substr(1), nullptr, 16);
    return {static_cast<std::uint8_t>(value >> 16), static_cast<std::uint8_t>(value >> 8), static_cast<std::uint8_t>(value)};
}

Kind kindOf(const std::string& painted, const nlohmann::json& entry) {
    parseColor(painted);
    Kind kind{entry.at("glyph").get<std::string>(), parseColor(entry.value("displayColor", painted)),
              entry.value("name", ""), entry.value("description", ""),
              entry.value("walkable", false), entry.value("hidden", false),
              roleOf(entry.value("role", "tile")), entry.value("offPath", "")};
    if (kind.glyphs.empty()) {
        throw std::runtime_error("glyph is empty");
    }
    return kind;
}

std::string hex(const stbi_uc* pixel) {
    char text[8];
    std::snprintf(text, sizeof text, "#%02x%02x%02x", pixel[0], pixel[1], pixel[2]);
    return text;
}

}

Level loadLevel(const std::filesystem::path& adventure, const std::string& scene) {
    const std::filesystem::path image = adventure / "scenes" / (scene + ".png");
    const std::filesystem::path legendFile = adventure / "legend.json";
    const nlohmann::json legend = readJson(legendFile);
    constexpr int channels = 3;
    int width = 0;
    int height = 0;
    std::unique_ptr<stbi_uc, decltype(&stbi_image_free)> pixels(
        stbi_load(image.string().c_str(), &width, &height, nullptr, channels), stbi_image_free);
    if (!pixels) {
        throw std::runtime_error("cannot read image " + image.string() + ": " + stbi_failure_reason());
    }

    std::vector<Kind> kinds;
    std::map<std::string, std::size_t> indexByColor;
    for (const auto& [color, entry] : legend.items()) {
        try {
            kinds.push_back(kindOf(color, entry));
        } catch (const std::exception& error) {
            throw std::runtime_error(legendFile.string() + ", " + color + ": " + error.what());
        }
        indexByColor[color] = kinds.size() - 1;
    }

    std::vector<std::size_t> cells;
    for (int i = 0; i < width * height; ++i) {
        std::string color = hex(pixels.get() + i * channels);
        auto index = indexByColor.find(color);
        if (index == indexByColor.end()) {
            throw std::runtime_error(image.string() + " uses " + color + " at " + std::to_string(i % width) + "," +
                                     std::to_string(i / width) + ", which " + legendFile.string() + " does not define");
        }
        cells.push_back(index->second);
    }
    return Level(width, std::move(kinds), std::move(cells));
}
