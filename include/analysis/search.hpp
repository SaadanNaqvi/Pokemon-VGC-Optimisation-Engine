#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "analysis/scorer.hpp"
#include "common/error_handler.hpp"

struct SearchConfig{
    size_t team_size = 6;
    size_t beam_width = 25;
    size_t candidate_pool = 60;
    int min_used = 100;
    size_t results = 5;
    std::vector<std::string> seed;
    std::vector<std::string> banned;
};

struct ScoredTeam{
    std::vector<std::string> members;
    TeamScore score;
};

// Beam search: grow teams one Pokemon at a time from the seed, keeping the beam_width best
// partial teams by score at each step. Candidates are the candidate_pool most-brought Pokemon
// with at least min_used games, minus the banned. beam_width = 1 is plain greedy.
// Returns up to `results` full teams, best first. The species clause (no repeats) is enforced here.
[[nodiscard]]
Result<std::vector<ScoredTeam>> search_teams(const TeamScorer& scorer, const UsageTable& usage, const SearchConfig& config);
