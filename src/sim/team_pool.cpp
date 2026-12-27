#include "sim/team_pool.hpp"

#include <algorithm>
#include <cmath>
#include <fstream>
#include <numeric>
#include <set>

namespace{
    std::string clause_id(const Dex& dex, const std::string& species){
        const SpeciesData* data = dex.species(species);
        if (!data) return to_id(species);
        return to_id(data->base_species.empty() ? data->name : data->base_species);
    }

    size_t weighted_index(const std::vector<double>& weights, std::mt19937_64& rng){
        std::discrete_distribution<size_t> dist(weights.begin(), weights.end());
        return dist(rng);
    }

    bool chance(std::mt19937_64& rng, double p){
        return std::uniform_real_distribution<double>(0.0, 1.0)(rng) < p;
    }

    bool has_item(const std::vector<std::string>& items, const std::string& item){
        return !item.empty() && std::find(items.begin(), items.end(), item) != items.end();
    }

    std::string pick_other(const BuildPool::Weighted& options, const std::string& current, std::mt19937_64& rng){
        std::vector<double> weights;
        for (size_t i = 0; i < options.values.size(); i++) weights.push_back(options.values[i] == current ? 0.0 : options.weights[i]);
        const double total = std::accumulate(weights.begin(), weights.end(), 0.0);
        if (total <= 0) return current;
        return options.values[weighted_index(weights, rng)];
    }

    std::vector<std::string> items_except(const BuildTeam& team, size_t skip){
        std::vector<std::string> items;
        for (size_t i = 0; i < team.size(); i++){
            if (i != skip) items.push_back(team[i].item);
        }
        return items;
    }
}

bool legal_team(const Dex& dex, const BuildTeam& team, const std::set<std::string>* allowed){
    std::set<std::string> species, items;
    for (const Build& b : team){
        if (!dex.species(b.species) || b.item.empty()) return false;
        if (allowed && !allowed->contains(to_id(b.species))) return false;
        if (!species.insert(clause_id(dex, b.species)).second) return false;
        if (!items.insert(b.item).second) return false;
        if (b.moves.size() != 4) return false;
        std::set<std::string> moves;
        for (const std::string& m : b.moves){
            if (!dex.move(m) || !moves.insert(m).second) return false;
        }
    }
    return true;
}

Result<std::set<std::string>> load_roster(const std::string& path){
    std::ifstream in(path);
    if (!in) return std::unexpected(Error{ErrorCode::Io, "could not open " + path});
    std::set<std::string> ids;
    try{
        for (const ojson& row : ojson::parse(in)){
            if (!json_or<bool>(row, "is_mega", false)) ids.insert(row.at("id").get<std::string>());
        }
    }
    catch (const std::exception& e){
        return std::unexpected(Error{ErrorCode::Parse, "bad roster file " + path + ": " + e.what()});
    }
    return ids;
}

std::string team_key(const BuildTeam& team){
    std::vector<std::string> parts;
    for (const Build& b : team){
        std::vector<std::string> moves = b.moves;
        std::sort(moves.begin(), moves.end());
        std::string part = b.species + "@" + b.item + "/" + b.ability + "/" + b.nature + "/";
        for (const std::string& m : moves) part += m + ",";
        parts.push_back(part);
    }
    std::sort(parts.begin(), parts.end());
    std::string key;
    for (const std::string& p : parts) key += p + ";";
    return key;
}

std::optional<Build> build_from_key(const std::string& species, const std::string& key){
    const std::vector<std::string> parts = split(key, '|');
    if (parts.size() != 4) return std::nullopt;
    Build b;
    b.species = species;
    b.item = parts[0];
    b.ability = parts[1];
    b.nature = parts[2];
    b.moves = split(parts[3], '+');
    return b;
}

BuildPool BuildPool::create(const Dex& dex, const UsageTable& usage, const SetTable& sets, int min_used, int min_sheets, const std::set<std::string>& allowed){
    BuildPool pool;
    pool.dex_ = &dex;
    pool.allowed_ = allowed;

    std::vector<std::string> names;
    for (const auto& [name, stats] : sets) names.push_back(name);
    std::sort(names.begin(), names.end());

    const auto weighted = [](const Counts& counts){
        Weighted w;
        for (const auto& [value, n] : top_counts(counts, 64)){
            if (n < 3 || value.empty()) continue;
            w.values.push_back(value);
            w.weights.push_back(n);
        }
        return w;
    };

    for (const std::string& name : names){
        const auto used = usage.find(name);
        if (used == usage.end() || used->second.used < min_used || !dex.species(name)) continue;
        if (!allowed.empty() && !allowed.contains(to_id(name))) continue;
        const SetStats& stats = sets.at(name);

        SpeciesPool sp;
        sp.name = name;
        sp.weight = std::sqrt(static_cast<double>(used->second.used));
        std::vector<std::pair<std::string, int>> keys;
        for (const auto& [key, build] : stats.builds){
            if (build.sheets >= min_sheets) keys.emplace_back(key, build.sheets);
        }
        std::sort(keys.begin(), keys.end());
        for (const auto& [key, sheets] : keys){
            auto build = build_from_key(name, key);
            if (!build || !legal_team(dex, BuildTeam{*build})) continue;
            sp.builds.push_back(std::move(*build));
            sp.build_weights.push_back(sheets);
        }
        if (sp.builds.empty()) continue;

        sp.items = weighted(stats.items);
        sp.abilities = weighted(stats.abilities);
        sp.natures = weighted(stats.natures);
        sp.moves = weighted(stats.moves);
        pool.index_[name] = pool.species_.size();
        pool.species_.push_back(std::move(sp));
    }
    return pool;
}

const BuildPool::SpeciesPool* BuildPool::find(const std::string& species) const{
    const auto it = index_.find(species);
    return it == index_.end() ? nullptr : &species_[it->second];
}

bool BuildPool::contains_species(const BuildTeam& team, const std::string& species) const{
    const std::string id = clause_id(*dex_, species);
    return std::any_of(team.begin(), team.end(), [&](const Build& b){ return clause_id(*dex_, b.species) == id; });
}

size_t BuildPool::pick_species(std::mt19937_64& rng, bool uniform) const{
    if (uniform) return std::uniform_int_distribution<size_t>(0, species_.size() - 1)(rng);
    std::vector<double> weights;
    for (const SpeciesPool& sp : species_) weights.push_back(sp.weight);
    return weighted_index(weights, rng);
}

std::optional<Build> BuildPool::random_build(const SpeciesPool& pool, std::mt19937_64& rng, const std::vector<std::string>& used_items, bool uniform) const{
    for (int attempt = 0; attempt < 12; attempt++){
        const size_t i = uniform ? std::uniform_int_distribution<size_t>(0, pool.builds.size() - 1)(rng) : weighted_index(pool.build_weights, rng);
        if (!has_item(used_items, pool.builds[i].item)) return pool.builds[i];
    }
    return std::nullopt;
}

std::optional<BuildTeam> BuildPool::random_team(std::mt19937_64& rng, double random_fraction, size_t size) const{
    if (species_.size() < size) return std::nullopt;
    for (int attempt = 0; attempt < 60; attempt++){
        BuildTeam team;
        std::vector<std::string> items;
        int guard = 0;
        while (team.size() < size && guard++ < 60){
            const bool uniform = chance(rng, random_fraction);
            const SpeciesPool& sp = species_[pick_species(rng, uniform)];
            if (contains_species(team, sp.name)) continue;
            auto build = random_build(sp, rng, items, uniform);
            if (!build) continue;
            items.push_back(build->item);
            team.push_back(std::move(*build));
        }
        if (team.size() == size && legal_team(*dex_, team, allowed_.empty() ? nullptr : &allowed_)) return team;
    }
    return std::nullopt;
}

std::optional<BuildTeam> BuildPool::mutate(const BuildTeam& team, std::mt19937_64& rng, double random_fraction) const{
    BuildTeam out = team;
    int changes = 1 + (chance(rng, 0.4) ? 1 : 0) + (chance(rng, 0.15) ? 1 : 0);
    std::vector<double> ops{12, 14, 34, 16, 6, 8};

    for (int c = 0; c < changes; c++){
        const size_t member = std::uniform_int_distribution<size_t>(0, out.size() - 1)(rng);
        Build& build = out[member];
        const SpeciesPool* sp = find(build.species);
        const size_t op = weighted_index(ops, rng);

        if (op == 0){
            const bool uniform = chance(rng, random_fraction);
            const SpeciesPool& next = species_[pick_species(rng, uniform)];
            if (contains_species(out, next.name)) continue;
            auto replacement = random_build(next, rng, items_except(out, member), uniform);
            if (replacement) build = std::move(*replacement);
        }
        else if (!sp) continue;
        else if (op == 1){
            for (int attempt = 0; attempt < 6; attempt++){
                auto replacement = random_build(*sp, rng, items_except(out, member), false);
                if (!replacement || team_key({*replacement}) == team_key({build})) continue;
                build = std::move(*replacement);
                break;
            }
        }
        else if (op == 2){
            const size_t slot = std::uniform_int_distribution<size_t>(0, build.moves.size() - 1)(rng);
            Weighted options;
            for (size_t i = 0; i < sp->moves.values.size(); i++){
                if (std::find(build.moves.begin(), build.moves.end(), sp->moves.values[i]) != build.moves.end()) continue;
                options.values.push_back(sp->moves.values[i]);
                options.weights.push_back(sp->moves.weights[i]);
            }
            if (!options.values.empty()) build.moves[slot] = options.values[weighted_index(options.weights, rng)];
        }
        else if (op == 3){
            const std::vector<std::string> taken = items_except(out, member);
            Weighted options;
            for (size_t i = 0; i < sp->items.values.size(); i++){
                if (has_item(taken, sp->items.values[i]) || sp->items.values[i] == build.item) continue;
                options.values.push_back(sp->items.values[i]);
                options.weights.push_back(sp->items.weights[i]);
            }
            if (!options.values.empty()) build.item = options.values[weighted_index(options.weights, rng)];
        }
        else if (op == 4) build.ability = pick_other(sp->abilities, build.ability, rng);
        else build.nature = pick_other(sp->natures, build.nature, rng);
    }
    if (!legal_team(*dex_, out, allowed_.empty() ? nullptr : &allowed_)) return std::nullopt;
    return out;
}

std::optional<BuildTeam> BuildPool::crossover(const BuildTeam& a, const BuildTeam& b, std::mt19937_64& rng) const{
    BuildTeam first = a;
    std::shuffle(first.begin(), first.end(), rng);
    BuildTeam child(first.begin(), first.begin() + static_cast<std::ptrdiff_t>(a.size() / 2));

    BuildTeam second = b;
    std::shuffle(second.begin(), second.end(), rng);
    std::vector<std::string> items;
    for (const Build& m : child) items.push_back(m.item);
    for (const Build& m : second){
        if (child.size() == a.size()) break;
        if (contains_species(child, m.species) || has_item(items, m.item)) continue;
        items.push_back(m.item);
        child.push_back(m);
    }
    if (child.size() != a.size() || !legal_team(*dex_, child, allowed_.empty() ? nullptr : &allowed_)) return std::nullopt;
    return child;
}
