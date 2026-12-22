#include "data_acq/showdown_scraper.hpp"
#include "data_acq/types.hpp"
#include "data_acq/util.hpp"

#include <algorithm>
#include <chrono>
#include <cpr/cpr.h>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
#include <unordered_set>

using json = nlohmann::json;
namespace fs = std::filesystem;

namespace {
    const std::vector<std::string> kFormats = {
        "gen9championsvgc2026regmdbo3",
        "gen9championsvgc2026regmd",
    };

    const char* kMetadataPath = "data/replays_metadata.json";
    const char* kReplayDir = "data/replays";

    const auto kSearchDelay = std::chrono::milliseconds(400);
    const auto kDownloadDelay = std::chrono::milliseconds(150);

    void pause(std::chrono::milliseconds d) { std::this_thread::sleep_for(d); }

    cpr::Response get_with_retry(const std::string& url){
        cpr::Response r;
        for (int attempt = 0; attempt < 4; attempt++){
            r = cpr::Get(cpr::Url{url},cpr::Header{{"User-Agent", "VGCOptimisationEngine/0.1"}},cpr::Timeout{30000});
            if (r.status_code == 200 || (r.status_code >= 400 && r.status_code < 500 && r.status_code != 429)) break;
            pause(std::chrono::seconds(3 * (attempt + 1)));
        }
        return r;
    }

    int get_rating(const json& replay){
        if (!replay.contains("rating") || !replay["rating"].is_number()) return 0;
        return replay["rating"].get<int>();
    }

    long long get_upload_time(const json& replay){
        if (!replay.contains("uploadtime") || !replay["uploadtime"].is_number()) return 0;
        return replay["uploadtime"].get<long long>();
    }

    std::string iso_time(long long unix_time){
        const std::time_t t = static_cast<std::time_t>(unix_time);
        std::tm tm{};
        gmtime_r(&t, &tm);
        char buf[32];
        std::strftime(buf, sizeof(buf), "%Y-%m-%dT%H:%M:%SZ", &tm);
        return buf;
    }

    std::vector<ReplayEntry> load_metadata(const std::string& path){
        std::vector<ReplayEntry> out;
        std::ifstream file(path);
        if (!file) return out;

        const json data = json::parse(file, nullptr, false);
        if (data.is_discarded() || !data.is_array()) return out;

        for (const auto& r : data) {
            if (!r.contains("id") || !r["id"].is_string()) continue;
            ReplayEntry e;
            e.id = r["id"].get<std::string>();
            e.format = r.value("format", "");
            e.players = r.value("players", std::vector<std::string>{});
            e.rating = (r.contains("rating") && r["rating"].is_number()) ? r["rating"].get<int>() : 0;
            e.upload_time = r.value("upload_time", 0LL);
            out.push_back(e);
        }
        return out;
    }

    void save_metadata(const std::vector<ReplayEntry>& replays, const std::string& path) {
        ojson out = ojson::array();
        for (const auto& e : replays){
            out.push_back({
                {"id", e.id},
                {"format", e.format},
                {"players", e.players},
                {"rating", e.rating > 0 ? ojson(e.rating) : ojson(nullptr)},
                {"uploaded", iso_time(e.upload_time)},
                {"upload_time", e.upload_time}
            });
        }

        if (!write_json_lines(path, out)) std::cerr << "Could not write " << path << std::endl;
    }

    void collect_format(const std::string& format, int max_pages, std::unordered_set<std::string>& seen, std::vector<ReplayEntry>& found){
        long long before = 0;
        size_t total = 0;

        for (int page = 1; max_pages <= 0 || page <= max_pages; page++){
            std::string url = "https://replay.pokemonshowdown.com/search.json?format=" + format;
            if (before > 0) url += "&before=" + std::to_string(before);

            const cpr::Response r = get_with_retry(url);
            if (r.status_code != 200){
                std::cerr << "Search failed (" << r.status_code << ") on page " << page << " of " << format << '\n';
                break;
            }

            const json data = json::parse(r.text, nullptr, false);
            if (data.is_discarded() || !data.is_array() || data.empty()) break;

            size_t added = 0;
            long long oldest = before;

            for (const auto& replay : data){
                if (!replay.contains("id") || !replay["id"].is_string()) continue;
                const long long t = get_upload_time(replay);
                if (t > 0 && (oldest == 0 || t < oldest)) oldest = t;

                const std::string id = replay["id"].get<std::string>();
                if (!seen.insert(id).second) continue;

                ReplayEntry e;
                e.id = id;
                e.format = replay.value("format", "");
                e.players = replay.value("players", std::vector<std::string>{});
                e.rating = get_rating(replay);
                e.upload_time = t;
                found.push_back(e);
                added++;
            }

            total += added;
            std::cout << format << " page " << page << ": +" << added << " (" << total << " total, back to " << iso_time(oldest) << ")\n";

            if (added == 0 || oldest == 0 || oldest == before) break;
            before = oldest;
            pause(kSearchDelay);
        }
    }

    bool download_replay(const std::string& replay_id){
        const fs::path path = fs::path(kReplayDir) / (replay_id + ".json");
        if (fs::exists(path)) return true;

        const cpr::Response r = get_with_retry("https://replay.pokemonshowdown.com/" + replay_id + ".json");
        if (r.status_code != 200){
            std::cerr << "Failed to download " << replay_id << " (" << r.status_code << ")\n";
            return false;
        }

        const json data = json::parse(r.text, nullptr, false);
        if (data.is_discarded() || !data.contains("log")){
            std::cerr << "Invalid replay data: " << replay_id << '\n';
            return false;
        }

        std::ofstream file(path);
        if (!file){
            std::cerr << "Could not save replay: " << replay_id << '\n';
            return false;
        }

        file << data.dump() << '\n';
        return true;
    }

}

int run_showdown_scraper(int max_pages_per_format) {
    fs::create_directories(kReplayDir);

    std::vector<ReplayEntry> all = load_metadata(kMetadataPath);
    std::unordered_set<std::string> seen;
    for (const auto& e : all) seen.insert(e.id);
    const size_t before_count = all.size();

    for(const auto& format : kFormats) {
        collect_format(format, max_pages_per_format, seen, all);
    }

    std::sort(all.begin(), all.end(), [](const ReplayEntry& a, const ReplayEntry& b) {
        return a.upload_time != b.upload_time ? a.upload_time > b.upload_time : a.id < b.id;
    });

    save_metadata(all, kMetadataPath);
    std::cout << "Metadata: " << all.size() << " replays (" << all.size() - before_count << " new)\n";

    size_t todo = 0;
    for(const auto& e : all) {
        if(!fs::exists(fs::path(kReplayDir) / (e.id + ".json"))) todo++;
    }
    std::cout << "Downloading " << todo << " replays...\n";

    size_t done = 0, failed = 0;
    for (const auto& e : all){
        const bool had = fs::exists(fs::path(kReplayDir) / (e.id + ".json"));
        if (download_replay(e.id)) {
            if (!had){
                done++;
                pause(kDownloadDelay);
                if (done % 100 == 0) std::cout << "  " << done << "/" << todo << '\n';
            }
        } 
        else failed++;
        
    }

    std::cout << "Downloaded " << done << " replays, " << failed << " failed.\n";
    return 0;
}
