#include "common/pokemon_json.hpp"

void to_json(ojson& j, const Pokemon& p){
    j = ojson{
        {"species", p.name()},
        {"item", p.item()},
        {"ability", p.ability()},
        {"moves", p.moves()},
        {"nature", p.nature()},
        {"gender", p.gender()},
        {"brought", p.brought()},
        {"lead", p.lead()}
    };
}

void from_json(const ojson& j, Pokemon& p){
    p = Pokemon(json_or<std::string>(j, "species", ""));
    p.set_item(json_or<std::string>(j, "item", ""));
    p.set_ability(json_or<std::string>(j, "ability", ""));
    p.set_moves(json_or<std::vector<std::string>>(j, "moves", {}));
    p.set_nature(json_or<std::string>(j, "nature", ""));
    p.set_gender(json_or<std::string>(j, "gender", ""));
    if (json_or<bool>(j, "brought", false)) p.mark_brought(json_or<bool>(j, "lead", false));
}
