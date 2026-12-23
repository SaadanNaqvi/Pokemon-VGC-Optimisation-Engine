#include "analysis/stats.hpp"

#include <unordered_set>

// Create a matrix that direclty compares pokemon winrates
MatchupTable compute_matchups(const std::vector<BattleEntry>& battles){
    MatchupTable matchups;
    std::unordered_map<std::string, std::unordered_set<std::string>> units;
    for (const BattleEntry& b : battles){
        if (!b.winner_side()) continue;
        const bool p1_won = b.won(Side::P1);
        for (const Pokemon& a : b.team(Side::P1)){
            if (!a.brought()) continue;
            for (const Pokemon& c : b.team(Side::P2)){
                if (!c.brought()) continue;
                const std::string ka = a.canonical_name(), kc = c.canonical_name();
                if (ka == kc){
                    MatchupStats& mirror = matchups[ka][ka]; mirror.games++; mirror.wins += 0.5;
                    units[ka + "|" + ka].insert(b.cluster_id());
                    continue;
                }
                MatchupStats& ac = matchups[ka][kc]; ac.games++; ac.wins += p1_won;
                MatchupStats& ca = matchups[kc][ka]; ca.games++; ca.wins += !p1_won;
                units[ka + "|" + kc].insert(b.cluster_id());
                units[kc + "|" + ka].insert(b.cluster_id());
            }
        }
    }

    for (auto& [a, inner] : matchups){
        for (auto& [c, stats] : inner) stats.clusters = static_cast<int>(units[a + "|" + c].size());
    }
    return matchups;
}

const MatchupStats* find_matchup(const MatchupTable& matchups, const std::string& a, const std::string& b){
    const auto row = matchups.find(a);
    if (row == matchups.end()) return nullptr;
    const auto cell = row->second.find(b);
    return cell == row->second.end() ? nullptr : &cell->second;
}
