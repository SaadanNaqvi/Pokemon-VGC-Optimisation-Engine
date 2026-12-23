#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "analysis/wilson.hpp"
#include "common/types.hpp"

// Counted per side per battle. in_team = on the 6, used = brought; leads, megas, wins and
// losses only count games where the Pokemon was brought. Games with no winner add to neither.
// clusters = independent units behind wins + losses (a Bo3 series per player, otherwise each game).
struct UsageStats{
    int in_team = 0;
    int used = 0;
    int mega_used = 0;
    int lead = 0;
    int wins = 0;
    int losses = 0;
    int clusters = 0;

    [[nodiscard]]
    double win_rate() const{
        const int games = wins + losses;
        return games == 0 ? 0.0 : static_cast<double>(wins) / games;
    }

    // Same win rate, but sized by clusters so games from one series don't count as independent
    [[nodiscard]]
    Interval win_interval() const{
        const int games = wins + losses;
        if (games == 0) return {};
        return wilson_interval(static_cast<double>(wins) * clusters / games, clusters);
    }
};

using UsageTable = std::unordered_map<std::string, UsageStats>;

[[nodiscard]]
UsageTable compute_usage(const std::vector<BattleEntry>& battles);
