#pragma once
#include <string>
#include <vector>

struct PokemonSet{
    std::string species;
    std::string item;
    std::string ability;
    std::vector<std::string> moves;
    std::string nature;
    std::string gender;
    bool brought = false; 
    bool lead = false;
};