#pragma once

#include <cstddef>
#include <string>
#include <unordered_map>
#include <utility>
#include <vector>

#include "analysis/wilson.hpp"
#include "common/types.hpp"

using Counts = std::unordered_map<std::string, int>;

// sheets = times this build appeared on a team sheet; games = times it was brought in a game
// with a winner; clusters = independent units behind games (a Bo3 series per player, else each game).
struct BuildStats{
    int sheets = 0;
    int games = 0;
    int wins = 0;
    int clusters = 0;

    [[nodiscard]]
    double win_rate() const;
    [[nodiscard]]
    Interval win_interval() const;
};

struct SetStats{
    int sheets = 0;
    Counts items;
    Counts abilities;
    Counts natures;
    Counts moves;
    std::unordered_map<std::string, BuildStats> builds;
};

using SetTable = std::unordered_map<std::string, SetStats>;

[[nodiscard]]
SetTable compute_sets(const std::vector<BattleEntry>& battles);

[[nodiscard]]
std::string build_key(const Pokemon& p);

[[nodiscard]]
std::vector<std::pair<std::string, int>> top_counts(const Counts& c, std::size_t k);

using BuildEntry = std::pair<const std::string, BuildStats>;

// Highest win interval lower bound among builds with at least min_games games; nullptr if none.
[[nodiscard]]
const BuildEntry* best_build(const SetStats& stats, int min_games);

// True when item is a Mega Stone for species: it ends in "ite" or "ite" + x/y/z and shares at
// least 4 leading letters with the species (so Eviolite does not count). Both go through to_id.
[[nodiscard]]
bool is_mega_stone(const std::string& species, const std::string& item);

// The item part of a build_key.
[[nodiscard]]
std::string build_item(const std::string& key);

struct ChosenBuild{
    std::string species;
    bool has_build = false; // false when the species has no build with enough data
    std::string key;
    std::string item;
    bool mega = false;
    BuildStats stats;
};

// One build per team member, in team order, with no item used twice (item clause). Each member
// tries its `options` best builds (those with at least min_games games, by win interval lower
// bound). Filling as many members as possible comes first, then the highest total lower bound.
// Members with no build with enough games, or whose only builds clash on items, come back with
// has_build false.
[[nodiscard]]
std::vector<ChosenBuild> assign_builds(const SetTable& sets, const std::vector<std::string>& team, int min_games, std::size_t options = 5);
