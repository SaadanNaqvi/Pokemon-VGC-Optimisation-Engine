#pragma once

#include <optional>
#include <random>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "analysis/sets.hpp"
#include "analysis/usage.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

// Species clause (no two of the same dex number), item clause (no item twice), four different
// known moves each, and every species in the dex.
// allowed: ids of the species the regulation permits; null = no roster check.
[[nodiscard]]
bool legal_team(const Dex& dex, const BuildTeam& team, const std::set<std::string>* allowed = nullptr);

// Ids of the species in the regulation roster (data/regulation_mons.json), Mega formes left out.
[[nodiscard]]
Result<std::set<std::string>> load_roster(const std::string& path = "data/regulation_mons.json");

// The same team in any order gives the same key.
[[nodiscard]]
std::string team_key(const BuildTeam& team);

// A build_key ("item|ability|nature|move+move+...") back into a Build; nullopt if malformed.
[[nodiscard]]
std::optional<Build> build_from_key(const std::string& species, const std::string& key);

// Every legal choice the data shows for each species: whole builds players ran, plus the items,
// abilities, natures and moves seen on that species so the search can combine them in ways nobody
// has. random_fraction is the chance that a pick ignores how popular it is.
class BuildPool{
    public:
        [[nodiscard]]
        static BuildPool create(const Dex& dex, const UsageTable& usage, const SetTable& sets, int min_used, int min_sheets, const std::set<std::string>& allowed = {});

        [[nodiscard]]
        size_t size() const{ return species_.size(); }

        [[nodiscard]]
        std::optional<BuildTeam> random_team(std::mt19937_64& rng, double random_fraction, size_t size = 6) const;

        // One to three changes; nullopt if the result is not a legal team
        [[nodiscard]]
        std::optional<BuildTeam> mutate(const BuildTeam& team, std::mt19937_64& rng, double random_fraction) const;

        [[nodiscard]]
        std::optional<BuildTeam> crossover(const BuildTeam& a, const BuildTeam& b, std::mt19937_64& rng) const;

        struct Weighted{
            std::vector<std::string> values;
            std::vector<double> weights;
        };

    private:
        struct SpeciesPool{
            std::string name;
            double weight = 1.0;
            std::vector<Build> builds;
            std::vector<double> build_weights;
            Weighted items, abilities, natures, moves;
        };

        [[nodiscard]]
        const SpeciesPool* find(const std::string& species) const;
        [[nodiscard]]
        std::optional<Build> random_build(const SpeciesPool& pool, std::mt19937_64& rng, const std::vector<std::string>& used_items, bool uniform) const;
        [[nodiscard]]
        size_t pick_species(std::mt19937_64& rng, bool uniform) const;
        [[nodiscard]]
        bool contains_species(const BuildTeam& team, const std::string& species) const;

        const Dex* dex_ = nullptr;
        std::set<std::string> allowed_;
        std::vector<SpeciesPool> species_;
        std::unordered_map<std::string, size_t> index_;
};
