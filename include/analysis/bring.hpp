#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "analysis/scorer.hpp"
#include "common/error_handler.hpp"

struct BringConfig{
    size_t bring_size = 4;
    size_t results = 3;
    bool by_lead = false; // weight their Pokemon by how often they lead (lead / in_team) instead of how often they are brought
};

struct BringChoice{
    std::vector<std::string> members;
    TeamScore score;
};

// Which of `mine` to bring against `theirs`. Every way of choosing bring_size of mine is scored
// With by_lead, selecting 2 of your 4 gives your best leads against their likely leads.
// Best first, at most `results`. Errors on unknown names, duplicates, or a bring larger than your team.
[[nodiscard]]
Result<std::vector<BringChoice>> select_bring(const TeamScorer& scorer, const UsageTable& usage, const std::vector<std::string>& mine, const std::vector<std::string>& theirs, const BringConfig& config = {});
