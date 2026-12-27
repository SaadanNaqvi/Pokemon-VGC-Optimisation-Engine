#pragma once

#include <string>

#include "common/error_handler.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

// Reads a team in Showdown's export text format ("Species @ Item", "Ability:", "Modest Nature",
// "- Move" lines, blocks split by blank lines). Items, abilities and natures become ids; nicknames,
// genders, levels, EVs and IVs are ignored. Species and moves must exist in the dex.
[[nodiscard]]
Result<BuildTeam> parse_paste(const Dex& dex, const std::string& text);
