#pragma once

#include <cstddef>
#include <string>
#include <vector>

#include "analysis/pairs.hpp"
#include "analysis/stats.hpp"
#include "analysis/usage.hpp"

struct ScorerConfig{
    size_t meta_size = 30;
    int min_games = 20;
    int min_pair_games = 50;
    double coverage_threshold = 0.45;
    double coverage_weight = 0.25;
    double synergy_weight = 1.0;
};

struct MetaEntry{
    std::string name;
    double weight = 0;
};

struct TeamScore{
    double total = 0;
    double matchup = 0;
    double coverage_penalty = 0;
    double synergy = 0;
    int pairs_used = 0; // pairs with enough games; the rest count as zero lift
    std::vector<std::string> uncovered;
};

// Scores a team of canonical names against the most brought Pokemon.
class TeamScorer{
    public:
        TeamScorer(const MatchupTable& matchups, const UsageTable& usage, const PairTable& pairs, ScorerConfig config = {});

        [[nodiscard]]
        TeamScore score(const std::vector<std::string>& team) const;

        // The same score against any list of threats instead of the meta; weights should sum to 1.
        [[nodiscard]]
        TeamScore score_against(const std::vector<std::string>& team, const std::vector<MetaEntry>& threats) const;

        // Lower bound of mon's win rate against opponent; 0.5 for a mirror or a matchup with fewer than min_games.
        [[nodiscard]]
        double matchup_value(const std::string& mon, const std::string& opponent) const;

        [[nodiscard]]
        const std::vector<MetaEntry>& meta() const{ return meta_; }

        [[nodiscard]]
        const ScorerConfig& config() const{ return config_; }
        
    private:
        const MatchupTable& matchups_;
        const UsageTable& usage_;
        const PairTable& pairs_;
        ScorerConfig config_;
        std::vector<MetaEntry> meta_;
};
