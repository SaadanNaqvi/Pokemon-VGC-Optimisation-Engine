#include <algorithm>
#include <atomic>
#include <mutex>
#include <chrono>
#include <cpr/cpr.h>
#include <ctime>
#include <filesystem>
#include <system_error>
#include <fstream>
#include <iostream>
#include <nlohmann/json.hpp>
#include <thread>
#include <unordered_set>

#include "data_acq/showdown_scraper.hpp"
#include "common/types.hpp"
#include "common/util.hpp"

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

    [[nodiscard]]
    Result<std::string> get_with_retry(const std::string& url){
        cpr::Response r;
        for (int attempt = 0; attempt < 4; attempt++){
            r = cpr::Get(cpr::Url{url},cpr::Header{{"User-Agent", "VGCOptimisationEngine/0.1"}},cpr::Timeout{30000});
            if (r.status_code == 200 || (r.status_code >= 400 && r.status_code < 500 && r.status_code != 429)) break;
            pause(std::chrono::seconds(3 * (attempt + 1)));
        }
        if(r.status_code != 200){
            const std::string why = r.status_code == 0 ? r.error.message : "HTTP " + std::to_string(r.status_code);
            return std::unexpected(Error{ErrorCode::Network, why + ": " + url});
        }
        return r.text;
    }

    fs::path replay_path(const std::string& id){
        return fs::path(kReplayDir) / (id + ".json");
    }

    // Non-throwing: a path we can't stat counts as "not on disk".
    bool on_disk(const fs::path& p){
        std::error_code ec;
        return fs::exists(p, ec);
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

    // A missing file is fine (first run -> empty list). An unreadable or corrupt file is an
    // error: carrying on with an empty list would make save_metadata overwrite the real one.
    [[nodiscard]]
    Result<std::vector<ReplayEntry>> load_metadata(const std::string& path){
        std::error_code ec;
        if (!fs::exists(path, ec)) {
            if (ec) return std::unexpected(Error{ErrorCode::Io, "cannot stat " + path + ": " + ec.message()});
            return std::vector<ReplayEntry>{};
        }

        std::ifstream file(path);
        if (!file) return std::unexpected(Error{ErrorCode::Io, "cannot open " + path});

        const json data = json::parse(file, nullptr, false);
        if (data.is_discarded() || !data.is_array()) {
            return std::unexpected(Error{ErrorCode::Parse, path + " is corrupt (not a JSON array); fix or delete it"});
        }

        std::vector<ReplayEntry> out;
        out.reserve(data.size());
        try{
            for (const auto& r : data) {
                if (!r.contains("id") || !r["id"].is_string()) continue;
                ReplayEntry e;
                e.id = r["id"].get<std::string>();
                e.format = r.value("format", "");
                e.players = r.value("players", std::vector<std::string>{});
                e.rating = (r.contains("rating") && r["rating"].is_number()) ? r["rating"].get<int>() : 0;
                e.upload_time = r.value("upload_time", 0LL);
                out.push_back(std::move(e));
            }
        }
        catch (const json::exception& ex){
            return std::unexpected(Error{ErrorCode::Format, path + ": " + ex.what()});
        }
        
        return out;
    }

    [[nodiscard]]
    Result<void> save_metadata(const std::vector<ReplayEntry>& replays, const std::string& path) {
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

        return write_json_lines(path, out);
    }

    [[nodiscard]]
    Result<void> collect_format(const std::string& format, int max_pages, std::unordered_set<std::string>& seen, std::vector<ReplayEntry>& found){
        long long before = 0;
        size_t total = 0;

        for(int page = 1; max_pages <= 0 || page <= max_pages; page++){
            std::string url = "https://replay.pokemonshowdown.com/search.json?format=" + format;
            if (before > 0) url += "&before=" + std::to_string(before);

            const auto r = get_with_retry(url);
            if (!r) return std::unexpected(r.error());

            const json data = json::parse(*r, nullptr, false);
            if (data.is_discarded() || !data.is_array()) return std::unexpected(Error{ErrorCode::Parse, "bad search response, page " + std::to_string(page) + " of " + format});
            if (data.empty()) break;

            size_t added = 0;
            long long oldest = before;

            try {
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
                    found.push_back(std::move(e));
                    added++;
                }
            } 
            catch (const json::exception& ex){
                return std::unexpected(Error{ErrorCode::Format,
                    "unexpected search entry, page " + std::to_string(page) + " of " + format + ": " + ex.what()});
            }

            total += added;
            std::cout << format << " page " << page << ": +" << added << " (" << total << " total, back to " << iso_time(oldest) << ")\n";

            if (added == 0 || oldest == 0 || oldest == before) break;
            before = oldest;
            pause(kSearchDelay);
        }

        return {};
    }

    [[nodiscard]]
    Result<void> download_replay(const std::string& replay_id){
        const fs::path path = replay_path(replay_id);
        if (on_disk(path)) return {};

        const auto r = get_with_retry("https://replay.pokemonshowdown.com/" + replay_id + ".json");
        if (!r) return std::unexpected(r.error());

        const json data = json::parse(*r, nullptr, false);
        if (data.is_discarded() || !data.is_object() || !data.contains("log")) {
            return std::unexpected(Error{ErrorCode::Format, "invalid replay data: " + replay_id});
        }

        std::ofstream file(path);
        if (!file) return std::unexpected(Error{ErrorCode::Io, "could not save replay: " + path.string()});

        file << data.dump() << '\n';
        file.flush();
        if (!file){
            file.close();
            std::error_code ec;
            fs::remove(path, ec);
            return std::unexpected(Error{ErrorCode::Io, "write failed: " + path.string()});
        }
        return {};
    }

}

Result<void> run_showdown_scraper(int max_pages_per_format, const ScrapeOptions& options) {
    std::error_code ec;
    fs::create_directories(kReplayDir, ec);
    if (ec) return std::unexpected(Error{ErrorCode::Io, std::string("cannot create ") + kReplayDir + ": " + ec.message()});

    auto loaded = load_metadata(kMetadataPath);
    if (!loaded) return std::unexpected(loaded.error());
    std::vector<ReplayEntry> all = std::move(*loaded);

    std::unordered_set<std::string> seen;
    for (const auto& e : all) seen.insert(e.id);
    const size_t before_count = all.size();

    for (const auto& format : kFormats) {
        // A failed format shouldn't throw away what we already collected: report, then carry on.
        if (auto r = collect_format(format, max_pages_per_format, seen, all); !r) {
            std::cerr << "warning: " << r.error().message << '\n';
        }
    }

    std::sort(all.begin(), all.end(), [](const ReplayEntry& a, const ReplayEntry& b) {
        return a.upload_time != b.upload_time ? a.upload_time > b.upload_time : a.id < b.id;
    });

    if (auto r = save_metadata(all, kMetadataPath); !r) return std::unexpected(r.error());
    std::cout << "Metadata: " << all.size() << " replays (" << all.size() - before_count << " new)\n";

    std::vector<const ReplayEntry*> queue;
    for (const auto& e : all) {
        if (on_disk(replay_path(e.id))) continue;
        if (options.min_rating > 0 && e.rating < options.min_rating) continue;
        queue.push_back(&e);
        if (options.limit > 0 && queue.size() >= options.limit) break;
    }
    const size_t todo = queue.size();
    const unsigned threads = static_cast<unsigned>(std::max(1, options.threads));
    std::cout << "Downloading " << todo << " replays on " << threads << " threads...\n";

    std::atomic<size_t> next{0}, done{0}, failed{0};
    std::mutex print_mutex;
    const auto worker = [&]() {
        while (true) {
            const size_t i = next.fetch_add(1);
            if (i >= queue.size()) return;
            if (auto r = download_replay(queue[i]->id); r) {
                const size_t n = done.fetch_add(1) + 1;
                pause(kDownloadDelay);
                if (n % 100 == 0) {
                    std::lock_guard<std::mutex> lock(print_mutex);
                    std::cout << "  " << n << "/" << todo << '\n' << std::flush;
                }
            } else {
                failed.fetch_add(1);
                std::lock_guard<std::mutex> lock(print_mutex);
                std::cerr << queue[i]->id << ": " << r.error().message << '\n';
            }
        }
    };
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; t++) pool.emplace_back(worker);
    for (std::thread& t : pool) t.join();

    std::cout << "Downloaded " << done << " replays, " << failed << " failed.\n";
    return {};
}
