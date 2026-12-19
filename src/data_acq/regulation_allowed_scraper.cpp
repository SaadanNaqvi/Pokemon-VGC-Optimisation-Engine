#include <string>
#include <iostream>
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>

using json = nlohmann::json;

void parse_data(const std::string& raw_json){

}

// Target folder data
int main(){    
    const cpr::Response r= cpr::Get(
        cpr::Url{"https://bulbagarden.net"},
        cpr::Parameters{
            {"action", "parse"},
            {"page", "Regulation_Set_M-D"},
            {"prop", "wikitext"},
            {"format", "json"}
        },

        cpr::Header{{"User-Agent", "PokemonRegScraper/1.0"}}
    );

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