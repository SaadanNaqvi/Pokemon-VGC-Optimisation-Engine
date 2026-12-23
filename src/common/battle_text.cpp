#include "common/battle_text.hpp"

#include <cctype>
#include <charconv>

#include "common/util.hpp"

LogLine::LogLine(std::string_view line) : raw_(line), parts_(split(line, '|')) {}

std::string_view LogLine::field(size_t i) const{
    return i < parts_.size() ? std::string_view(parts_[i]) : std::string_view();
}

namespace battle_text{
    std::string normalise(std::string_view s){
        std::string out;
        for (unsigned char c : s){
            if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
        }
        return out;
    }

    std::string_view side_of(std::string_view ident){
        return ident.substr(0, 2);
    }

    std::string_view nick_of(std::string_view ident){
        const size_t p = ident.find(": ");
        return p == std::string_view::npos ? ident : ident.substr(p + 2);
    }

    std::string_view species_of(std::string_view details){
        return details.substr(0, details.find(','));
    }

    std::string_view base_species(std::string_view species){
        return species.substr(0, species.find('-'));
    }

    int to_int(std::string_view text){
        int value = 0;
        std::from_chars(text.data(), text.data() + text.size(), value);
        return value;
    }

    // Packed team: NICK|SPECIES|ITEM|ABILITY|MOVES|NATURE|EVS|GENDER|IVS|SHINY|LEVEL|... joined by ']'
    TeamList parse_team(std::string_view packed){
        TeamList team;

        for (const auto& member : split(packed, ']')){
            const auto f = split(member, '|');
            if (f.size() < 5) continue;

            const auto at = [&](size_t i) -> const std::string&{
                static const std::string empty;
                return i < f.size() ? f[i] : empty;
            };

            PokemonSet p;
            p.species = at(1).empty() ? at(0) : at(1);
            p.item = at(2);
            p.ability = at(3);
            p.moves = split(at(4), ',');
            p.nature = at(5);
            p.gender = at(7);
            team.push_back(std::move(p));
        }

        return team;
    }

    // Exact species match first, then base species ("Rotom-Wash" vs "Rotom").
    std::optional<size_t> claim_slot(TeamList& team, std::string_view species, bool lead){
        const std::string want = normalise(species);
        const std::string base = normalise(base_species(species));

        for (int pass = 0; pass < 2; pass++){
            for (size_t i = 0; i < team.size(); i++){
                if (team[i].brought) continue;
                const bool match = pass == 0 ? normalise(team[i].species) == want
                                             : normalise(base_species(team[i].species)) == base;
                if (!match) continue;
                team[i].brought = true;
                team[i].lead = lead;
                return i;
            }
        }
        return std::nullopt;
    }
}
