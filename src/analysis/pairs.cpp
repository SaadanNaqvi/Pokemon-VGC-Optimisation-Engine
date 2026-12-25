#include "analysis/pairs.hpp"

#include <unordered_set>

std::string pair_key(const std::string& a, const std::string& b){
    return a < b ? a + "+" + b : b + "+" + a;
}

PairTable compute_pairs(const std::vector<BattleEntry>& battles){
    PairTable pairs;
    std::unordered_map<std::string, std::unordered_set<std::string>> units;

    for (const BattleEntry& b : battles){
        for (Side s : {Side::P1, Side::P2}){
            const std::vector<const Pokemon*> brought = brought_members(b.team(s));
            for (size_t i = 0; i < brought.size(); i++){
                for (size_t j = i + 1; j < brought.size(); j++){
                    const std::string a = brought[i]->canonical_name(), c = brought[j]->canonical_name();
                    if (a == c) continue;

                    const std::string key = pair_key(a, c);
                    PairStats& p = pairs[key];
                    p.together++;
                    if (brought[i]->lead() && brought[j]->lead()) p.lead++;
                    if (!b.winner_side()) continue;

                    (b.won(s) ? p.wins : p.losses)++;
                    units[key].insert(b.cluster_id(s));
                }
            }
        }
    }

    for (const auto& [key, ids] : units) pairs[key].clusters = static_cast<int>(ids.size());
    return pairs;
}

const PairStats* find_pair(const PairTable& pairs, const std::string& a, const std::string& b){
    const auto it = pairs.find(pair_key(a, b));
    return it == pairs.end() ? nullptr : &it->second;
}
