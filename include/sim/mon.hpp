#pragma once

#include <array>
#include <string>
#include <vector>

#include "common/error_handler.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

struct Mon{
    const SpeciesData* species = nullptr;
    std::vector<std::string> types;
    Stats stats{};
    Stats spread{};
    std::string nature;
    std::string item;
    std::string ability;
    std::vector<std::string> moves;
    double hp = 1.0;
    std::string status;
    std::array<int, 6> boosts{};
    bool megaed = false;

    [[nodiscard]]
    bool has_type(const std::string& type) const;
};

// Champions: stat = base + stat points + 20 (HP: + 75), then the nature. IVs are 31 and the level is 50.
[[nodiscard]]
Stats champion_stats(const SpeciesData& species, const Stats& spread, const NatureData& nature);

// Stat points for a build: 66 in total, at most 32 in one stat. A role-based heuristic: offensive
// builds max their attack stat and Speed, bulky builds max HP and a defence. A stat the nature
// lowers gets nothing.
[[nodiscard]]
Result<Stats> optimal_spread(const Dex& dex, const Build& build);

[[nodiscard]]
Result<Mon> make_mon(const Dex& dex, const Build& build);

// Takes the mega forme if the item is its stone; returns whether it changed.
bool mega_evolve(const Dex& dex, Mon& mon);
