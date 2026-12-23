#include "analysis/stats.hpp"

// Create a matrix that direclty compares pokemon winrates
MatchupTable compute_matchups(const std::vector<BattleEntry>& battles){
    MatchupTable matchups;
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
                    continue;
                }
                MatchupStats& ac = matchups[ka][kc]; ac.games++; ac.wins += p1_won;
                MatchupStats& ca = matchups[kc][ka]; ca.games++; ca.wins += !p1_won;
            }
        }
    }
    return matchups;
}

const MatchupStats* find_matchup(const MatchupTable& matchups, const std::string& a, const std::string& b){
    const auto row = matchups.find(a);
    if (row == matchups.end()) return nullptr;
    const auto cell = row->second.find(b);
    return cell == row->second.end() ? nullptr : &cell->second;
}
