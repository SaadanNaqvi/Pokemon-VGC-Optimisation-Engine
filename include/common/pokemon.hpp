#pragma once

#include <string>
#include <string_view>
#include <vector>

class Pokemon{
    public:
        Pokemon() = default;
        explicit Pokemon(std::string name);
        Pokemon(std::string name, std::string species, std::string form);

        const std::string& name() const { return name_; }
        const std::string& id() const { return id_; }
        const std::string& species() const { return species_; }
        const std::string& form() const { return form_; }

        [[nodiscard]]
        bool is_mega() const;

        [[nodiscard]]
        std::string canonical_name() const;

        [[nodiscard]]
        bool is_named(std::string_view name) const;

        [[nodiscard]]
        bool is_species(std::string_view species) const;

        const std::string& item() const { return item_; }
        const std::string& ability() const { return ability_; }
        const std::string& nature() const { return nature_; }
        const std::string& gender() const { return gender_; }
        const std::vector<std::string>& moves() const { return moves_; }

        void set_item(std::string item) { item_ = std::move(item); }
        void set_ability(std::string ability) { ability_ = std::move(ability); }
        void set_nature(std::string nature) { nature_ = std::move(nature); }
        void set_gender(std::string gender) { gender_ = std::move(gender); }
        void set_moves(std::vector<std::string> moves) { moves_ = std::move(moves); }

        [[nodiscard]]
        bool has_build() const;

        [[nodiscard]]
        bool has_move(std::string_view move) const;

        [[nodiscard]]
        bool has_item(std::string_view item) const;

        [[nodiscard]]
        bool has_ability(std::string_view ability) const;

        bool brought() const { return brought_; }
        bool lead() const { return lead_; }
        void mark_brought(bool lead);

        int dex_num() const { return dex_num_; }
        bool battle_only() const { return battle_only_; }
        void set_dex_num(int dex_num) { dex_num_ = dex_num; }
        void set_battle_only(bool battle_only) { battle_only_ = battle_only; }

    private:
        std::string name_;
        std::string id_;
        std::string species_;
        std::string form_;

        std::string item_;
        std::string ability_;
        std::string nature_;
        std::string gender_;
        std::vector<std::string> moves_;

        bool brought_ = false;
        bool lead_ = false;

        int dex_num_ = 0;
        bool battle_only_ = false;
};

using Team = std::vector<Pokemon>;

[[nodiscard]]
std::vector<const Pokemon*> brought_members(const Team& team);

[[nodiscard]]
std::vector<const Pokemon*> lead_members(const Team& team);

[[nodiscard]]
const Pokemon* find_member(const Team& team, std::string_view name_or_species);
