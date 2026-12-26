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

bool is_mega_stone(const std::string& species, const std::string& item){
    const std::string s = to_id(species), i = to_id(item);
    const auto ends_with = [&](const char* suffix){
        const std::string x = suffix;
        return i.size() >= x.size() && i.compare(i.size() - x.size(), x.size(), x) == 0;
    };
    if (!(ends_with("ite") || ends_with("itex") || ends_with("itey") || ends_with("itez"))) return false;

    size_t common = 0;
    while (common < s.size() && common < i.size() && s[common] == i[common]) common++;
    return common >= 4;
}

std::string build_item(const std::string& key){
    return key.substr(0, key.find('|'));
}

namespace{
    // Larger than any total of lower bounds, so filling more members always beats a better build
    constexpr double kAssignedBonus = 10.0;

    struct Option{
        const BuildEntry* build = nullptr;
        double value = 0;
    };

    struct Best{
        double value = -1;
        std::vector<const BuildEntry*> picks;
    };

    void assign(const std::vector<std::vector<Option>>& options, size_t member, double value, std::vector<const BuildEntry*>& picks, std::unordered_set<std::string>& items, Best& best){
        if (member == options.size()){
            if (value > best.value){
                best.value = value;
                best.picks = picks;
            }
            return;
        }
        for (const Option& option : options[member]){
            const std::string item = build_item(option.build->first);
            if (items.contains(item)) continue;
            items.insert(item);
            picks.push_back(option.build);
            assign(options, member + 1, value + kAssignedBonus + option.value, picks, items, best);
            picks.pop_back();
            items.erase(item);
        }
        picks.push_back(nullptr);
        assign(options, member + 1, value, picks, items, best);
        picks.pop_back();
    }
}

std::vector<ChosenBuild> assign_builds(const SetTable& sets, const std::vector<std::string>& team, int min_games, std::size_t options){
    std::vector<std::vector<Option>> choices(team.size());
    for (size_t i = 0; i < team.size(); ++i){
        const auto it = sets.find(team[i]);
        if (it == sets.end()) continue;
        for (const BuildEntry& entry : it->second.builds){
            if (entry.second.games >= min_games) choices[i].push_back({&entry, entry.second.win_interval().low});
        }
        std::sort(choices[i].begin(), choices[i].end(), [](const Option& a, const Option& b){
            return a.value != b.value ? a.value > b.value : a.build->first < b.build->first;
        });
        if (choices[i].size() > options) choices[i].resize(options);
    }

    Best best;
    std::vector<const BuildEntry*> picks;
    std::unordered_set<std::string> items;
    assign(choices, 0, 0.0, picks, items, best);

    std::vector<ChosenBuild> out(team.size());
    for (size_t i = 0; i < team.size(); ++i){
        out[i].species = team[i];
        if (i >= best.picks.size() || !best.picks[i]) continue;
        out[i].has_build = true;
        out[i].key = best.picks[i]->first;
        out[i].item = build_item(out[i].key);
        out[i].mega = is_mega_stone(team[i], out[i].item);
        out[i].stats = best.picks[i]->second;
    }
    return out;
}
