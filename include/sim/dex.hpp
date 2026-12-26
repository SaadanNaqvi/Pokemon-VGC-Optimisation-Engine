#pragma once

#include <array>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>

#include "common/error_handler.hpp"

enum class Stat{ Hp = 0, Atk, Def, Spa, Spd, Spe };
using Stats = std::array<int, 6>;

[[nodiscard]]
int stat_index(std::string_view name);

enum class Category{ Physical, Special, Status };

struct SpeciesData{
    std::string id;
    std::string name;
    std::string base_species;
    std::vector<std::string> types;
    Stats base{};
    std::vector<std::string> abilities;
    bool nfe = false;
};

struct MoveData{
    std::string id;
    std::string name;
    std::string type;
    Category category = Category::Status;
    int power = 0;
    int accuracy = 0;
    int priority = 0;
    std::string target;
    int hits_min = 1;
    int hits_max = 1;
    bool contact = false;
    bool sound = false;
    bool bullet = false;
    bool punch = false;
    bool bite = false;
    bool slicing = false;
    int recoil_num = 0;
    int recoil_den = 1;
    int heal_num = 0;
    int heal_den = 1;
    bool fixed_damage = false;
    bool ohko = false;
    bool has_secondary = false;
    bool self_destruct = false;
    int off_stat = -1;
    int def_stat = -1;
    bool off_from_target = false;
    std::string status;
    std::string volatile_status;
    std::string side_condition;
    std::string weather;
    std::string terrain;
    std::string pseudo_weather;
    std::string self_switch;
    bool force_switch = false;
    std::array<int, 6> boosts{};
    std::array<int, 6> self_boosts{};

    [[nodiscard]]
    bool hits_all_foes() const{ return target == "allAdjacentFoes" || target == "allAdjacent"; }

    [[nodiscard]]
    bool spread() const{ return hits_all_foes(); }
};

struct ItemData{
    std::string id;
    std::string name;
    std::unordered_map<std::string, std::string> mega_stone;
};

struct NatureData{
    std::string id;
    int plus = -1;
    int minus = -1;
};

class Dex{
    public:
        [[nodiscard]]
        static Result<Dex> load(const std::string& path);

        [[nodiscard]]
        const SpeciesData* species(std::string_view name) const;

        [[nodiscard]]
        const MoveData* move(std::string_view name) const;

        [[nodiscard]]
        const ItemData* item(std::string_view name) const;

        [[nodiscard]]
        const NatureData* nature(std::string_view name) const;

        // Damage multiplier of an attacking type against a defender with these types (0, 0.25, ..., 4)
        [[nodiscard]]
        double effectiveness(const std::string& attack_type, const std::vector<std::string>& defender_types) const;

        // The mega forme `species` takes when holding item_id, or nullptr
        [[nodiscard]]
        const SpeciesData* mega_forme(const SpeciesData& species, std::string_view item_id) const;

    private:
        std::unordered_map<std::string, SpeciesData> species_;
        std::unordered_map<std::string, MoveData> moves_;
        std::unordered_map<std::string, ItemData> items_;
        std::unordered_map<std::string, NatureData> natures_;
        std::unordered_map<std::string, std::unordered_map<std::string, int>> damage_taken_;
};
