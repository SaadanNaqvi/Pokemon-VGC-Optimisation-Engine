#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/types.hpp"

using TeamList = std::vector<PokemonSet>;

class LogLine{
    public:
        explicit LogLine(std::string_view line);

        std::string_view raw() const { return raw_; }
        std::string_view type() const { return field(1); }
        std::string_view field(size_t i) const;
        size_t size() const { return parts_.size(); }

    private:
        std::string_view raw_;
        std::vector<std::string> parts_;
};

namespace battle_text{
    [[nodiscard]]
    std::string normalise(std::string_view s);

    [[nodiscard]]
    std::string_view side_of(std::string_view ident);

    [[nodiscard]]
    std::string_view nick_of(std::string_view ident);

    [[nodiscard]]
    std::string_view species_of(std::string_view details);

    [[nodiscard]]
    std::string_view base_species(std::string_view species);

    [[nodiscard]]
    int to_int(std::string_view text);

    [[nodiscard]]
    TeamList parse_team(std::string_view packed);

    [[nodiscard]]
    std::optional<size_t> claim_slot(TeamList& team, std::string_view species, bool lead);
}
