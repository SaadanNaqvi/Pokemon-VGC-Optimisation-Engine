#pragma once

#include <string>
#include <vector>

#include "common/util.hpp"

// One Pokemon as the analysis stores it: ids for the item, ability and moves.
struct Build{
    std::string species;
    std::string item;
    std::string ability;
    std::string nature;
    std::vector<std::string> moves;
};

void to_json(ojson& j, const Build& b);
void from_json(const ojson& j, Build& b);

using BuildTeam = std::vector<Build>;
