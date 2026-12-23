#include "common/battle_text.hpp"

#include <charconv>

#include "common/util.hpp"

LogLine::LogLine(std::string_view line) : raw_(line), parts_(split(line, '|')) {}

std::string_view LogLine::field(size_t i) const{
    return i < parts_.size() ? std::string_view(parts_[i]) : std::string_view();
}

namespace battle_text{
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

    int to_int(std::string_view text){
        int value = 0;
        std::from_chars(text.data(), text.data() + text.size(), value);
        return value;
    }

    // Packed team: NICK|SPECIES|ITEM|ABILITY|MOVES|NATURE|EVS|GENDER|IVS|SHINY|LEVEL|... joined by ']'
    Team parse_team(std::string_view packed){
        Team team;

        for (const auto& member : split(packed, ']')){
            const auto f = split(member, '|');
            if (f.size() < 5) continue;

            const auto at = [&](size_t i) -> const std::string&{
                static const std::string empty;
                return i < f.size() ? f[i] : empty;
            };

            Pokemon p(at(1).empty() ? at(0) : at(1));
            p.set_item(at(2));
            p.set_ability(at(3));
            p.set_moves(split(at(4), ','));
            p.set_nature(at(5));
            p.set_gender(at(7));
            team.push_back(std::move(p));
        }

        return team;
    }

    // Exact name first, then same species ("Rotom-Wash" in the log vs "Rotom" on the sheet).
    std::optional<size_t> claim_slot(Team& team, std::string_view species, bool lead){
        const Pokemon seen{std::string(species)};

        for (int pass = 0; pass < 2; pass++){
            for (size_t i = 0; i < team.size(); i++){
                if (team[i].brought()) continue;
                const bool match = pass == 0 ? team[i].id() == seen.id() : team[i].is_species(seen.species());
                if (!match) continue;
                team[i].mark_brought(lead);
                return i;
            }
        }
        return std::nullopt;
    }
}
