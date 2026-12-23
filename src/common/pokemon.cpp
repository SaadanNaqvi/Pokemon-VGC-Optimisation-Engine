#include "common/pokemon.hpp"

#include <algorithm>
#include <array>

#include "common/util.hpp"

namespace{
    constexpr std::array<std::string_view, 11> kHyphenatedSpecies = {
        "Ho-Oh", "Porygon-Z", "Jangmo-o", "Hakamo-o", "Kommo-o", "Wo-Chien",
        "Chien-Pao", "Ting-Lu", "Chi-Yu", "Nidoran-F", "Nidoran-M",
    };

    constexpr std::array<std::string_view, 8> kCosmeticFamilies = {
        "Vivillon", "Alcremie", "Sinistcha", "Poltchageist", "Maushold", "Florges", "Flabebe", "Furfrou",
    };

    bool starts_with_word(std::string_view name, std::string_view prefix){
        return name.starts_with(prefix) && (name.size() == prefix.size() || name[prefix.size()] == '-');
    }

    size_t species_length(std::string_view name){
        for (const auto s : kHyphenatedSpecies){
            if (starts_with_word(name, s)) return s.size();
        }
        const size_t dash = name.find('-');
        return dash == std::string_view::npos ? name.size() : dash;
    }

    bool contains_id(const std::vector<std::string>& values, std::string_view wanted){
        const std::string id = to_id(wanted);
        return std::any_of(values.begin(), values.end(), [&](const std::string& v){ return to_id(v) == id; });
    }
}

Pokemon::Pokemon(std::string name) : name_(std::move(name)), id_(to_id(name_)){
    const size_t n = species_length(name_);
    species_ = name_.substr(0, n);
    if (n < name_.size()) form_ = name_.substr(n + 1);
}

Pokemon::Pokemon(std::string name, std::string species, std::string form)
    : name_(std::move(name)), id_(to_id(name_)), species_(std::move(species)), form_(std::move(form)){}

bool Pokemon::is_mega() const{
    return form_.find("Mega") != std::string::npos;
}

std::string Pokemon::canonical_name() const{
    const bool cosmetic = !form_.empty() && !is_mega()
        && std::find(kCosmeticFamilies.begin(), kCosmeticFamilies.end(), species_) != kCosmeticFamilies.end();
    return cosmetic ? species_ : name_;
}

bool Pokemon::is_named(std::string_view name) const{
    return to_id(name) == id_;
}

bool Pokemon::is_species(std::string_view species) const{
    return to_id(species) == to_id(species_);
}

bool Pokemon::has_build() const{
    return !item_.empty() || !ability_.empty() || !moves_.empty();
}

bool Pokemon::has_move(std::string_view move) const{
    return contains_id(moves_, move);
}

bool Pokemon::has_item(std::string_view item) const{
    return !item_.empty() && to_id(item_) == to_id(item);
}

bool Pokemon::has_ability(std::string_view ability) const{
    return !ability_.empty() && to_id(ability_) == to_id(ability);
}

void Pokemon::mark_brought(bool lead){
    brought_ = true;
    lead_ = lead;
}

std::vector<const Pokemon*> brought_members(const Team& team){
    std::vector<const Pokemon*> out;
    for (const auto& p : team){
        if (p.brought()) out.push_back(&p);
    }
    return out;
}

std::vector<const Pokemon*> lead_members(const Team& team){
    std::vector<const Pokemon*> out;
    for (const auto& p : team){
        if (p.lead()) out.push_back(&p);
    }
    return out;
}

const Pokemon* find_member(const Team& team, std::string_view name_or_species){
    for (const auto& p : team){
        if (p.is_named(name_or_species)) return &p;
    }
    for (const auto& p : team){
        if (p.is_species(name_or_species)) return &p;
    }
    return nullptr;
}
