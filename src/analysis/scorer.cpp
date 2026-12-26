#include "analysis/scorer.hpp"

#include <algorithm>

TeamScorer::TeamScorer(const MatchupTable& matchups, const UsageTable& usage, const PairTable& pairs, ScorerConfig config) : matchups_(matchups), usage_(usage), pairs_(pairs), config_(config){
    for (const auto& [name, u]: usage_){
        if (u.used > 0) meta_.push_back({name, static_cast<double>(u.used)});
    }
    std::sort(meta_.begin(), meta_.end(), [](const MetaEntry& a, const MetaEntry& b){
        return a.weight != b.weight ? a.weight > b.weight : a.name < b.name;
    });
    if (meta_.size() > config_.meta_size) meta_.resize(config_.meta_size);

    double total = 0;
    for (const MetaEntry& m : meta_) total += m.weight;
    for (MetaEntry& m : meta_) m.weight /= total;
}

double TeamScorer::matchup_value(const std::string& mon, const std::string& opponent) const{
    if (mon == opponent) return 0.5;
    const MatchupStats* cell = find_matchup(matchups_, mon, opponent);
    if (!cell || cell->games < config_.min_games) return 0.5;
    return cell->win_interval().low;
}

TeamScore TeamScorer::score(const std::vector<std::string>& team) const{
    return score_against(team, meta_);
}

TeamScore TeamScorer::score_against(const std::vector<std::string>& team, const std::vector<MetaEntry>& threats) const{
    TeamScore result;

    double uncovered_weight = 0;
    for (const MetaEntry& threat : threats){
        double best = 0;
        for (const std::string& mon : team) best = std::max(best, matchup_value(mon, threat.name));
        result.matchup += threat.weight * best;
        if (best < config_.coverage_threshold){
            result.uncovered.push_back(threat.name);
            uncovered_weight += threat.weight;
        }
    }
    result.coverage_penalty = config_.coverage_weight * uncovered_weight;

    double lift_sum = 0;
    for (size_t i = 0; i < team.size(); i++){
        for (size_t j = i + 1; j < team.size(); j++){
            const PairStats* pair = find_pair(pairs_, team[i], team[j]);
            if (!pair || pair->wins + pair->losses < config_.min_pair_games) continue;
            const auto a = usage_.find(team[i]), b = usage_.find(team[j]);
            if (a == usage_.end() || b == usage_.end()) continue;

            lift_sum += pair->win_rate() - 0.5 * (a->second.win_rate() + b->second.win_rate());
            result.pairs_used++;
        }
    }
    const size_t pair_count = team.size() * (team.size() - 1) / 2;
    if (pair_count > 0) result.synergy = config_.synergy_weight * lift_sum / static_cast<double>(pair_count);

    result.total = result.matchup - result.coverage_penalty + result.synergy;
    return result;
}
