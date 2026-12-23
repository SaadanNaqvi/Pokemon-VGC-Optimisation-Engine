#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include "common/types.hpp"

// wins is a double because a mirror match (the same Pokemon on both sides) is half a win
struct MatchupStats{
    double wins = 0;
    int games = 0;

    [[nodiscard]]
    double win_rate() const{ return games == 0 ? 0.0 : wins / games; }
};

using MatchupTable = std::unordered_map<std::string, std::unordered_map<std::string, MatchupStats>>;

[[nodiscard]]
MatchupTable compute_matchups(const std::vector<BattleEntry>& battles);

// nullptr if a and b never met
[[nodiscard]]
const MatchupStats* find_matchup(const MatchupTable& matchups, const std::string& a, const std::string& b);