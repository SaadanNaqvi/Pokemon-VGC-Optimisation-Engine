// Want to extract all the past game data

#include "data_acq/showdown_scraper.hpp"
#include "data_acq/types.hpp"

#include <iostream>
#include <cpr/cpr.h>
#include <nlohmann/json.hpp>
#include <unordered_set>
#include <vector>
#include <fstream>

using json = nlohmann::json;

namespace {
    void download_replay(const std::string& replay_id){
        std::string endpoint = "https://replay.pokemonshowdown.com/" + replay_id + ".json";

        const cpr::Response r = cpr::Get(cpr::Url{endpoint});

        if(r.status_code != 200){
            std::cerr << "Failed to download: " << replay_id << '\n';
            return;
        }

        json data = json::parse(r.text, nullptr, false);

        if(data.is_discarded() || !data.contains("log")){
            std::cerr << "Invalid replay data: " << replay_id << '\n';
            return;
        }

        std::ofstream file("data/replays/" + replay_id + ".json");

        if(!file) {
            std::cerr << "Could not save replay: " << replay_id << '\n';
            return;
        }

        file << data.dump(2) << '\n';

        std::cout << "Downloaded: " << replay_id << '\n';
    }

    int get_rating(const json& replay) {
        if(!replay.contains("rating") || replay["rating"].is_null()) return 0;

        return replay["rating"].get<int>();
    }

    long long get_upload_time(const json& replay) {
        if(!replay.contains("uploadtime") || replay["uploadtime"].is_null()) return 0;

        return replay["uploadtime"].get<long long>();
    }

    void save_replays_json(const std::vector<ReplayEntry>& replays, const std::string& filepath) {
        json out = json::array();

        for (const auto& entry : replays){
            out.push_back({
                {"id", entry.id},
                {"format", entry.format},
                {"players", entry.players},
                {"rating", entry.rating},
                {"upload_time", entry.upload_time}
            });
        }

        std::ofstream file(filepath);

        if (!file){
            std::cerr << "Could not open " << filepath << std::endl;
            return;
        }

        file << out.dump(2) << std::endl;
    }

    void parse_replays(const std::string& raw_json){
        json data = json::parse(raw_json, nullptr, false);

        if (data.is_discarded() || !data.is_array()){
            std::cerr << "Unexpected JSON structure.\n";
            return;
        }

        std::vector<ReplayEntry> replays;
        std::unordered_set<std::string> seen;

        for(const auto& replay: data){
            if(!replay.contains("id") || !replay["id"].is_string()) continue;
            std::string id = replay["id"].get<std::string>();

            if (!seen.insert(id).second) continue;

            ReplayEntry entry;

            entry.id = id;
            entry.format = replay.value("format", "");
            entry.players = replay.value("players", std::vector<std::string>{});
            entry.rating = get_rating(replay);
            entry.upload_time = get_upload_time(replay);

            replays.push_back(entry);
        }

        std::cout << "Total replays found: " << replays.size() << "\n\n";

        for (const auto& entry : replays){
            std::cout << entry.id << '\n';

            for (const auto& player : entry.players) std::cout << player << " ";

            std::cout << "\nRating: " << entry.rating << "\n\n";
        }

        save_replays_json(replays, "data/replays_metadata.json");

        for(const auto& entry : replays){
            download_replay(entry.id);
        }
    }

}

// Target folder data
int run_showdown_scraper(){

    std::string endpoint = "https://replay.pokemonshowdown.com/search.json?format=gen9championsvgc2026regmdbo3";
    const cpr::Response r= cpr::Get(cpr::Url{endpoint});

    switch(r.status_code){
        case 200:   
            parse_replays(r.text);
            break;
        default:
            std::cerr << "Request failed with status: " << r.status_code << std::endl;
            return 1;

    }

    return 0;
}