#include "analysis/usage.hpp"

#include <unordered_set>

UsageTable compute_usage(const std::vector<BattleEntry>& battles){
    UsageTable usage;
    std::unordered_map<std::string, std::unordered_set<std::string>> units;

    for(const BattleEntry& b : battles){
        for (Side s : {Side::P1, Side::P2}){
            for (const Pokemon& mon : b.team(s)){
                const std::string key = mon.canonical_name();
                UsageStats& u = usage[key];
                u.in_team++;
                if (!mon.brought()) continue;

                u.used++;
                if (mon.lead()) u.lead++;
                if (b.mega_evolved(s, mon)) u.mega_used++;
                if (!b.winner_side()) continue;

                (b.won(s) ? u.wins : u.losses)++;
                units[key].insert(b.cluster_id(s));
            }
        }
    }

    for (const auto& [key, ids] : units) usage[key].clusters = static_cast<int>(ids.size());
    return usage;
}
