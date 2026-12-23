#pragma once
#include <string>
#include <unordered_map>
#include <vector>
#include "analysis/wilson.hpp"
#include "common/types.hpp"

// wins is a double because a mirror match (the same Pokemon on both sides) is half a win
struct MatchupStats{
    double wins = 0;
    int games = 0;
    int clusters = 0; // independent units behind `games`: a Bo3 series, otherwise each game

    [[nodiscard]]
    double win_rate() const{ return games == 0 ? 0.0 : wins / games; }

    [[nodiscard]]
    Interval win_interval() const{
        if (games == 0) return {};
        return wilson_interval(wins * clusters / games, clusters);
    }
};

using MatchupTable = std::unordered_map<std::string, std::unordered_map<std::string, MatchupStats>>;

[[nodiscard]]
MatchupTable compute_matchups(const std::vector<BattleEntry>& battles);

// nullptr if a and b never met
[[nodiscard]]
const MatchupStats* find_matchup(const MatchupTable& matchups, const std::string& a, const std::string& b);