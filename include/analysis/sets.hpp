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
