#include "data_acq/regulation_scraper.hpp"
#include "data_acq/types.hpp"
#include "data_acq/util.hpp"

#include <algorithm>
#include <cpr/cpr.h>
#include <iostream>
#include <nlohmann/json.hpp>
#include <optional>

using json = nlohmann::json;

namespace {
    const std::string kFormatsDataUrl = "https://raw.githubusercontent.com/smogon/pokemon-showdown/master/data/mods/champions/formats-data.ts";
    const std::string kPokedexUrl = "https://play.pokemonshowdown.com/data/pokedex.json";

    std::optional<std::string> fetch(const std::string& url){
        const cpr::Response r = cpr::Get(
            cpr::Url{url},
            cpr::Header{{"User-Agent", "VGCOptimisationEngine/0.1"}},
            cpr::Timeout{30000});

        if (r.status_code != 200) {
            std::cerr << "Request failed (" << r.status_code << "): " << url << '\n';
            return std::nullopt;
        }
        return r.text;
    }

    std::vector<std::string> eligible_ids(const std::string& ts) {
        std::vector<std::string> ids;
        std::string current;
        bool nonstandard = false;

        auto flush = [&] {
            if (!current.empty() && !nonstandard) ids.push_back(current);
            current.clear();
        };

        for (const auto& line : split(ts, '\n')) {
            const bool entry_start = line.size() > 4 && line[0] == '\t' && line[1] != '\t' &&
                                    line.compare(line.size() - 3, 3, ": {") == 0;
            if (entry_start) {
                flush();
                current = line.substr(1, line.size() - 4);
                nonstandard = false;
            } else if (!current.empty() && line.rfind("\t\t", 0) == 0 &&
                    line.find("isNonstandard") != std::string::npos) {
                nonstandard = true;
            }
        }
        flush();

        return ids;
    }

    void save_roster_json(const std::vector<PokemonEntry>& roster, const std::string& filepath) {
        ojson out = ojson::array();

        for (const auto& e : roster) {
            out.push_back({
                {"dex_num", e.dex_num},
                {"id", e.id},
                {"name", e.name},
                {"species", e.species},
                {"form", e.form},
                {"is_mega", e.is_mega},
                {"battle_only", e.battle_only}
            });
        }

        if (!write_json_lines(filepath, out)) {
            std::cerr << "Could not write " << filepath << std::endl;
        }
    }

}

int run_regulation_scraper(){
    const auto formats = fetch(kFormatsDataUrl);
    const auto dex_raw = fetch(kPokedexUrl);
    if (!formats || !dex_raw) return 1;

    const json dex = json::parse(*dex_raw, nullptr, false);
    if (dex.is_discarded() || !dex.is_object()) {
        std::cerr << "Unexpected pokedex JSON.\n";
        return 1;
    }

    std::vector<PokemonEntry> roster;

    for (const auto& id : eligible_ids(*formats)) {
        const auto it = dex.find(id);
        if (it == dex.end()) {
            std::cerr << "Warning: " << id << " is legal but missing from the pokedex\n";
            continue;
        }

        PokemonEntry e;
        e.id = id;
        e.name = it->value("name", id);
        e.dex_num = it->value("num", 0);
        e.species = it->contains("baseSpecies") ? it->value("baseSpecies", e.name) : e.name;
        e.form = it->contains("forme") ? it->value("forme", "") : "";
        e.is_mega = e.form.find("Mega") != std::string::npos;
        e.battle_only = it->contains("battleOnly") && !(*it)["battleOnly"].is_null();
        roster.push_back(e);
    }

    std::sort(roster.begin(), roster.end(), [](const PokemonEntry& a, const PokemonEntry& b) {
        return a.dex_num != b.dex_num ? a.dex_num < b.dex_num : a.id < b.id;
    });

    const auto megas = std::count_if(roster.begin(), roster.end(), [](const auto& e) { return e.is_mega; });
    const auto battle_only = std::count_if(roster.begin(), roster.end(), [](const auto& e) { return e.battle_only; });
    std::cout << "Legal entries: " << roster.size() << " (" << megas << " megas, " << battle_only << " battle-only formes)\n";

    save_roster_json(roster, "data/regulation_mons.json");
    return 0;
}
