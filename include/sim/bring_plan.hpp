#pragma once

#include <vector>

#include "analysis/wilson.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

struct BringOption{
    std::vector<int> order; // positions in our team, the first two lead
    double score = 0;
    double wins = 0;
    int games = 0;

    [[nodiscard]]
    Interval interval() const{ return wilson_interval(wins, games); }
};

struct BringPlan{
    // advantage[i][j]: our Pokemon i against their Pokemon j, damage dealt minus damage taken (-1 to 1)
    std::vector<std::vector<double>> advantage;
    std::vector<BringOption> options; // every way to pick four, best score first
};

// Ranks every group of four of our Pokemon against their whole team with the damage calculator:
// each one's strength against all of theirs, plus a smaller reward for covering every Pokemon of
// theirs. No battles are played.
[[nodiscard]]
BringPlan rank_brings(const Dex& dex, const BuildTeam& mine, const BuildTeam& theirs);
