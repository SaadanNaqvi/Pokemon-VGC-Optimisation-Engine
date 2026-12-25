#pragma once

#include <string>
#include <unordered_map>
#include <vector>

#include "analysis/wilson.hpp"
#include "common/types.hpp"

// Two Pokemon brought on the same team. together = games brought together; lead = both led;
// wins/losses only count games with a winner; clusters = independent units behind wins + losses.
struct PairStats{
    int together = 0;
    int lead = 0;
    int wins = 0;
    int losses = 0;
    int clusters = 0;

    [[nodiscard]]
    double win_rate() const{
        const int games = wins + losses;
        return games == 0 ? 0.0 : static_cast<double>(wins) / games;
    }

    [[nodiscard]]
    Interval win_interval() const{
        const int games = wins + losses;
        if (games == 0) return {};
        return wilson_interval(static_cast<double>(wins) * clusters / games, clusters);
    }
};

using PairTable = std::unordered_map<std::string, PairStats>;

// "a+b" with the two canonical names in alphabetical order.
[[nodiscard]]
std::string pair_key(const std::string& a, const std::string& b);

[[nodiscard]]
PairTable compute_pairs(const std::vector<BattleEntry>& battles);

[[nodiscard]]
const PairStats* find_pair(const PairTable& pairs, const std::string& a, const std::string& b);
