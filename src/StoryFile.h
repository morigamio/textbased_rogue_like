#pragma once

#include <filesystem>

#include "Story.h"

Character loadCharacter(const std::filesystem::path& file);
Story loadStory(const std::filesystem::path& adventure, const Character& hero = {});
