#include "data_acq/regulation_scraper.hpp"
#include "data_acq/types.hpp"

#include <iostream>
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <unordered_set>
#include <vector>
#include <fstream>
#include <string>

using json = nlohmann::json;

namespace{
    void save_roster_json(const std::vector<PokemonEntry>& roster, const std::string& filepath){
        json out = json::array();

        for (const auto& entry : roster){
            out.push_back({
                {"dex_num", entry.dex_num},
                {"species", entry.species},
                {"form", entry.form},
                {"full_name", entry.species + entry.form},
                {"is_mega", entry.form.rfind("-Mega", 0) == 0}
            });
        }

        std::ofstream file(filepath);
        file << out.dump(2) << "\n";
    }

    void parse_roster(const std::string& raw_json){
        json data = json::parse(raw_json, nullptr, false);
        if (data.is_discarded() || !data.contains("parse") || !data["parse"].contains("wikitext")){
            std::cerr << "Unexpected JSON structure.\n";
            return;
        }

        std::string wikitext = data["parse"]["wikitext"]["*"].get<std::string>();
        std::vector<PokemonEntry> roster;

        size_t pos = 0;

        while ((pos = wikitext.find("{{ChampsCard|", pos)) != std::string::npos) {
            size_t line_end = wikitext.find('\n', pos);
            std::string card = wikitext.substr(pos, line_end - pos);

            size_t p1 = card.find('|') + 1;
            size_t p2 = card.find('|', p1);
            std::string dex = card.substr(p1, p2 - p1);
            size_t p3 = card.find_first_of("|}", p2 + 1);
            std::string species = card.substr(p2 + 1, p3 - (p2 + 1));
            std::string form;
            size_t ig_pos = card.find("ig=");
            if(ig_pos != std::string::npos){
                size_t ig_start = ig_pos + 3;
                size_t ig_end = card.find_first_of("|}", ig_start);
                form = card.substr(ig_start, ig_end - ig_start);
            }

            roster.push_back({dex, species, form});
            pos = line_end;
        }

        std::cout << "Total legal entries (including forms & Megas): " << roster.size() << "\n\n";
        for(const auto& entry : roster){
            if (entry.form.empty()) std::cout << "[" << entry.dex_num << "] " << entry.species << "\n";   
            else std::cout << "[" << entry.dex_num << "] " << entry.form << " (Base: " << entry.species << ")\n";
        }

        save_roster_json(roster, "data/regulation_mons.json");
    }
}

int run_regulation_scraper(){
    const cpr::Response r= cpr::Get(
        cpr::Url{"https://bulbapedia.bulbagarden.net/w/api.php"},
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
            parse_roster(r.text);
            break;
        default:
            std::cerr << "Request failed with status: " << r.status_code << std::endl;
            return 1;

    }

    return 0;
}