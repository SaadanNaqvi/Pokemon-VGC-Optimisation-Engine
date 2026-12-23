#pragma once

#include "common/pokemon.hpp"
#include "common/util.hpp"

// nlohmann ADL hooks: ojson(pokemon), ojson(team), json.get<Pokemon>().
// The "species" key holds name() so existing battles.json files keep loading.
void to_json(ojson& j, const Pokemon& p);
void from_json(const ojson& j, Pokemon& p);
