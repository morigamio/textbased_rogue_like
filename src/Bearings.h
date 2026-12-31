#pragma once

#include <map>
#include <string>

#include "Level.h"
#include "Story.h"

std::map<std::string, Bearing> bearings(const Level& level, Position from, Position onward, Position back);
