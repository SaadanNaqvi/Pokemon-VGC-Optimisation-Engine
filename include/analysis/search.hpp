#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "analysis/scorer.hpp"
#include "analysis/sets.hpp"
#include "common/error_handler.hpp"

struct SearchConfig{
    size_t team_size = 6;
    size_t beam_width = 25;
    size_t candidate_pool = 60;
    int min_used = 100;
    int min_build_games = 30; // candidates need a build with this many games; 0 turns the rule off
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
// with at least min_used games and a build with at least min_build_games games, minus the banned.
// Seeded Pokemon are exempt from both. beam_width = 1 is plain greedy.
// Returns up to `results` full teams, best first. When min_build_games > 0 every unseeded member
// can also be given a build without repeating an item (item clause), or the team is dropped. The species clause (no repeats) is enforced here.
[[nodiscard]]
Result<std::vector<ScoredTeam>> search_teams(const TeamScorer& scorer, const UsageTable& usage, const SetTable& sets, const SearchConfig& config);
