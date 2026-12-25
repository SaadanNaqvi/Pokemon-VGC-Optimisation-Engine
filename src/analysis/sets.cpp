#include "analysis/sets.hpp"

#include <algorithm>
#include <unordered_set>

#include "common/util.hpp"

double BuildStats::win_rate() const{
    return games == 0 ? 0.0 : static_cast<double>(wins) / games;
}

Interval BuildStats::win_interval() const{
    if (games == 0) return {};
    return wilson_interval(static_cast<double>(wins) * clusters / games, clusters);
}

std::string build_key(const Pokemon& p){
    std::vector<std::string> moves;
    for (const std::string& m : p.moves()) moves.push_back(to_id(m));
    std::sort(moves.begin(), moves.end());

    std::string key = to_id(p.item()) + "|" + to_id(p.ability()) + "|" + to_id(p.nature()) + "|";
    for (size_t i = 0; i < moves.size(); i++){
        if (i > 0) key += "+";
        key += moves[i];
    }
    return key;
}

std::vector<std::pair<std::string, int>> top_counts(const Counts& c, std::size_t k){
    std::vector<std::pair<std::string, int>> rows(c.begin(), c.end());
    const auto order = [](const auto& a, const auto& b){
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    };
    if (rows.size() > k){
        std::partial_sort(rows.begin(), rows.begin() + static_cast<std::ptrdiff_t>(k), rows.end(), order);
        rows.resize(k);
    }
    else std::sort(rows.begin(), rows.end(), order);
    return rows;
}

const BuildEntry* best_build(const SetStats& stats, int min_games){
    const BuildEntry* best = nullptr;
    for (const BuildEntry& entry : stats.builds){
        if (entry.second.games < min_games) continue;
        if (!best){
            best = &entry;
            continue;
        }
        const double lo = entry.second.win_interval().low, best_lo = best->second.win_interval().low;
        if (lo > best_lo || (lo == best_lo && entry.first < best->first)) best = &entry;
    }
    return best;
}

SetTable compute_sets(const std::vector<BattleEntry>& battles){
    SetTable table;
    std::unordered_map<std::string, std::unordered_set<std::string>> units;

    for (const BattleEntry& b : battles){
        for (Side s : {Side::P1, Side::P2}){
            if (!b.has_sheet(s)) continue;
            for (const Pokemon& member : b.team(s)){
                if (!member.has_build()) continue;

                const std::string species = member.canonical_name();
                const std::string key = build_key(member);
                SetStats& stats = table[species];
                stats.sheets++;
                stats.items[to_id(member.item())]++;
                stats.abilities[to_id(member.ability())]++;
                stats.natures[to_id(member.nature())]++;
                for (const std::string& m : member.moves()) stats.moves[to_id(m)]++;

                BuildStats& build = stats.builds[key];
                build.sheets++;
                if (!member.brought() || !b.winner_side()) continue;

                build.games++;
                if (b.won(s)) build.wins++;
                units[species + "#" + key].insert(b.cluster_id(s));
            }
        }
    }

    for (auto& [species, stats] : table){
        for (auto& [key, build] : stats.builds){
            const auto it = units.find(species + "#" + key);
            build.clusters = it == units.end() ? 0 : static_cast<int>(it->second.size());
        }
    }
    return table;
}
