#pragma once

#include <filesystem>
#include <string>

#include "Level.h"

Level loadLevel(const std::filesystem::path& adventure, const std::string& scene);
