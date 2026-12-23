#include "analysis/usage.hpp"

UsageTable compute_usage(const std::vector<BattleEntry>& battles){
    UsageTable usage;

    for (const BattleEntry& b : battles){
        for (Side s : {Side::P1, Side::P2}){
            for (const Pokemon& mon : b.team(s)){
                UsageStats& u = usage[mon.canonical_name()];
                u.in_team++;
                if (!mon.brought()) continue;

                u.used++;
                if (mon.lead()) u.lead++;
                if (b.mega_evolved(s, mon)) u.mega_used++;
                if (b.winner_side()) (b.won(s) ? u.wins : u.losses)++;
            }
        }
    }

    return usage;
}
