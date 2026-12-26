#include "sim/build.hpp"

void to_json(ojson& j, const Build& b){
    j = ojson{{"species", b.species}, {"item", b.item}, {"ability", b.ability}, {"nature", b.nature}, {"moves", b.moves}};
}

void from_json(const ojson& j, Build& b){
    b.species = j.at("species").get<std::string>();
    b.item = json_or<std::string>(j, "item", "");
    b.ability = json_or<std::string>(j, "ability", "");
    b.nature = json_or<std::string>(j, "nature", "serious");
    b.moves = json_or<std::vector<std::string>>(j, "moves", {});
}
