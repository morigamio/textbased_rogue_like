#pragma once

#include <string>
#include <vector>

#include "Level.h"
#include "Story.h"

std::vector<std::string> misplacedPlaces(const Story& story, const Level& level);
std::vector<std::string> ambiguousWords(const Story& story);
std::vector<std::string> unusedFlags(const Story& story);
std::vector<std::string> unusedWaypoints(const Story& story, const Level& level);
std::vector<std::string> mismatchedExits(const Story& story, const Level& level);
