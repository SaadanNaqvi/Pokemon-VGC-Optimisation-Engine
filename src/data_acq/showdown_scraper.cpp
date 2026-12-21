// Want to extract all the past game data

#include <iostream>
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <unordered_set>
#include <vector>
#include <fstream>
#include <string>

using json = nlohmann::json;

void parse_data(const std::string& raw_json){
    std::cout << raw_json << std::endl;
}

// Target folder data
int main(){

    std::string endpoint = "https://replay.pokemonshowdown.com/search.json?format=gen9championsvgc2026regmdbo3";
    const cpr::Response r= cpr::Get(cpr::Url{endpoint});

    switch(r.status_code){
        case 200:   
            parse_data(r.text);
            break;
        default:
            std::cerr << "Request failed with status: " << r.status_code << std::endl;
            return 1;

    }

    return 0;
}