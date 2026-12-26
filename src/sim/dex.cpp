#include "sim/dex.hpp"

#include <fstream>

#include "common/util.hpp"

int stat_index(std::string_view name){
    if (name == "hp") return 0;
    if (name == "atk") return 1;
    if (name == "def") return 2;
    if (name == "spa") return 3;
    if (name == "spd") return 4;
    if (name == "spe") return 5;
    return -1;
}

namespace{
    Stats stats_from_json(const ojson& j){
        Stats s{};
        for (const auto& [key, value] : j.items()){
            const int i = stat_index(key);
            if (i >= 0) s[static_cast<size_t>(i)] = value.get<int>();
        }
        return s;
    }

    std::array<int, 6> boosts_from_json(const ojson& j, const char* key){
        std::array<int, 6> b{};
        const auto it = j.find(key);
        if (it == j.end() || !it->is_object()) return b;
        for (const auto& [name, value] : it->items()){
            const int i = stat_index(name);
            if (i >= 0) b[static_cast<size_t>(i)] = value.get<int>();
        }
        return b;
    }

    void fraction_from_json(const ojson& j, const char* key, int& num, int& den){
        const auto it = j.find(key);
        if (it == j.end() || !it->is_array() || it->size() != 2) return;
        num = (*it)[0].get<int>();
        den = (*it)[1].get<int>();
    }

    SpeciesData species_from_json(const ojson& j){
        SpeciesData s;
        s.id = json_or<std::string>(j, "id", "");
        s.name = json_or<std::string>(j, "name", "");
        s.base_species = json_or<std::string>(j, "baseSpecies", s.name);
        s.types = json_or<std::vector<std::string>>(j, "types", {});
        s.abilities = json_or<std::vector<std::string>>(j, "abilities", {});
        s.nfe = json_or<bool>(j, "nfe", false);
        if (j.contains("baseStats")) s.base = stats_from_json(j["baseStats"]);
        return s;
    }

    MoveData move_from_json(const ojson& j){
        MoveData m;
        m.id = json_or<std::string>(j, "id", "");
        m.name = json_or<std::string>(j, "name", "");
        m.type = json_or<std::string>(j, "type", "Normal");
        const std::string category = json_or<std::string>(j, "category", "Status");
        m.category = category == "Physical" ? Category::Physical : category == "Special" ? Category::Special : Category::Status;
        m.power = json_or<int>(j, "basePower", 0);
        m.accuracy = json_or<int>(j, "accuracy", 0);
        m.priority = json_or<int>(j, "priority", 0);
        m.target = json_or<std::string>(j, "target", "normal");

        const auto hits = j.find("multihit");
        if (hits != j.end()){
            if (hits->is_array() && hits->size() == 2){
                m.hits_min = (*hits)[0].get<int>();
                m.hits_max = (*hits)[1].get<int>();
            }
            else if (hits->is_number()) m.hits_min = m.hits_max = hits->get<int>();
        }

        if (j.contains("flags") && j["flags"].is_object()){
            const ojson& f = j["flags"];
            m.contact = f.contains("contact");
            m.sound = f.contains("sound");
            m.bullet = f.contains("bullet");
            m.punch = f.contains("punch");
            m.bite = f.contains("bite");
            m.slicing = f.contains("slicing");
        }

        fraction_from_json(j, "recoil", m.recoil_num, m.recoil_den);
        fraction_from_json(j, "heal", m.heal_num, m.heal_den);
        m.fixed_damage = j.contains("damage");
        m.ohko = j.contains("ohko");
        m.has_secondary = json_or<bool>(j, "hasSecondary", false);
        m.self_destruct = j.contains("selfdestruct");

        const std::string off = json_or<std::string>(j, "overrideOffensiveStat", "");
        const std::string def = json_or<std::string>(j, "overrideDefensiveStat", "");
        if (!off.empty()) m.off_stat = stat_index(off);
        if (!def.empty()) m.def_stat = stat_index(def);
        m.off_from_target = json_or<std::string>(j, "overrideOffensivePokemon", "") == "target";

        m.status = json_or<std::string>(j, "status", "");
        m.volatile_status = json_or<std::string>(j, "volatileStatus", "");
        m.side_condition = json_or<std::string>(j, "sideCondition", "");
        m.weather = json_or<std::string>(j, "weather", "");
        m.terrain = json_or<std::string>(j, "terrain", "");
        m.pseudo_weather = json_or<std::string>(j, "pseudoWeather", "");
        const auto self_switch = j.find("selfSwitch");
        if (self_switch != j.end()) m.self_switch = self_switch->is_string() ? self_switch->get<std::string>() : "true";
        m.force_switch = j.contains("forceSwitch");
        m.boosts = boosts_from_json(j, "boosts");
        m.self_boosts = boosts_from_json(j, "selfBoosts");
        return m;
    }

    ItemData item_from_json(const ojson& j){
        ItemData item;
        item.id = json_or<std::string>(j, "id", "");
        item.name = json_or<std::string>(j, "name", "");
        if (j.contains("megaStone") && j["megaStone"].is_object()){
            for (const auto& [base, mega] : j["megaStone"].items()) item.mega_stone[base] = mega.get<std::string>();
        }
        return item;
    }

    NatureData nature_from_json(const ojson& j){
        NatureData n;
        n.id = json_or<std::string>(j, "id", "");
        n.plus = stat_index(json_or<std::string>(j, "plus", ""));
        n.minus = stat_index(json_or<std::string>(j, "minus", ""));
        return n;
    }
}

Result<Dex> Dex::load(const std::string& path){
    std::ifstream in(path);
    if (!in) return std::unexpected(Error{ErrorCode::Io, "could not open " + path + " (run `npm run setup` in sim/ first)"});

    Dex dex;
    try{
        const ojson root = ojson::parse(in);
        for (const auto& j : root.at("species")){
            SpeciesData s = species_from_json(j);
            dex.species_[s.id] = std::move(s);
        }
        for (const auto& j : root.at("moves")){
            MoveData m = move_from_json(j);
            dex.moves_[m.id] = std::move(m);
        }
        for (const auto& j : root.at("items")){
            ItemData i = item_from_json(j);
            dex.items_[i.id] = std::move(i);
        }
        for (const auto& j : root.at("natures")){
            NatureData n = nature_from_json(j);
            dex.natures_[n.id] = std::move(n);
        }
        for (const auto& j : root.at("types")){
            auto& row = dex.damage_taken_[j.at("name").get<std::string>()];
            for (const auto& [attack, code] : j.at("damageTaken").items()) row[attack] = code.get<int>();
        }
    }
    catch (const std::exception& e){
        return std::unexpected(Error{ErrorCode::Parse, "bad dex file " + path + ": " + e.what()});
    }
    return dex;
}

namespace{
    template <typename Table>
    const typename Table::mapped_type* lookup(const Table& table, std::string_view name){
        const auto it = table.find(to_id(name));
        return it == table.end() ? nullptr : &it->second;
    }
}

const SpeciesData* Dex::species(std::string_view name) const{ return lookup(species_, name); }
const MoveData* Dex::move(std::string_view name) const{ return lookup(moves_, name); }
const ItemData* Dex::item(std::string_view name) const{ return lookup(items_, name); }
const NatureData* Dex::nature(std::string_view name) const{ return lookup(natures_, name); }

double Dex::effectiveness(const std::string& attack_type, const std::vector<std::string>& defender_types) const{
    double multiplier = 1.0;
    for (const std::string& defender : defender_types){
        const auto row = damage_taken_.find(defender);
        if (row == damage_taken_.end()) continue;
        const auto code = row->second.find(attack_type);
        if (code == row->second.end()) continue;
        if (code->second == 1) multiplier *= 2.0;
        else if (code->second == 2) multiplier *= 0.5;
        else if (code->second == 3) multiplier = 0.0;
    }
    return multiplier;
}

const SpeciesData* Dex::mega_forme(const SpeciesData& species, std::string_view item_id) const{
    const ItemData* item = this->item(item_id);
    if (!item || item->mega_stone.empty()) return nullptr;
    auto it = item->mega_stone.find(species.base_species);
    if (it == item->mega_stone.end()) it = item->mega_stone.find(species.name);
    if (it == item->mega_stone.end()) return nullptr;
    return this->species(it->second);
}
