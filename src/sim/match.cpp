#include "sim/match.hpp"

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <thread>

#include "sim/battle.hpp"
#include "sim/smart_player.hpp"

namespace{
    struct Task{
        size_t spec;
        int game;
    };

    Result<std::unique_ptr<Player>> make_player(const Dex& dex, const Seat& mine, const Seat& theirs, std::uint64_t seed){
        if (mine.kind == PlayerKind::Random) return std::make_unique<RandomPlayer>(seed);
        const auto features = SmartFeatures::parse(mine.variant);
        if (!features) return std::unexpected(features.error());
        auto smart = SmartPlayer::create(dex, *mine.team, *theirs.team, mine.bring, *features);
        if (!smart) return std::unexpected(smart.error());
        return std::unique_ptr<Player>(std::move(*smart));
    }
}

std::vector<MatchResult> play_matches(const Dex& dex, const std::vector<MatchSpec>& specs, const MatchOptions& options){
    std::vector<MatchResult> results(specs.size());
    std::vector<Task> tasks;
    for (size_t s = 0; s < specs.size(); s++){
        for (int g = 0; g < specs[s].games; g++) tasks.push_back({s, g});
    }

    std::atomic<size_t> next{0};
    std::mutex mutex;

    const auto worker = [&](){
        while (true){
            const size_t index = next.fetch_add(1);
            if (index >= tasks.size()) return;
            const Task task = tasks[index];
            const MatchSpec& spec = specs[task.spec];
            {
                std::lock_guard<std::mutex> lock(mutex);
                if (results[task.spec].error) continue;
            }

            const bool a_first = task.game % 2 == 0;
            const std::uint64_t base = static_cast<std::uint64_t>(spec.seed) * 1000 + static_cast<std::uint64_t>(task.game) * 2;
            const auto pa = make_player(dex, spec.a, spec.b, base);
            const auto pb = make_player(dex, spec.b, spec.a, base + 1);
            if (!pa || !pb){
                std::lock_guard<std::mutex> lock(mutex);
                results[task.spec].error = !pa ? pa.error() : pb.error();
                continue;
            }

            BattleOptions battle;
            battle.showdown_dir = options.showdown_dir;
            battle.format_id = options.format_id;
            const std::string& first = a_first ? *spec.a.packed : *spec.b.packed;
            const std::string& second = a_first ? *spec.b.packed : *spec.a.packed;
            const int best_of = std::max(1, options.best_of);
            int won_a = 0, won_b = 0, turns = 0, invalid = 0;
            bool timed_out = false;
            std::optional<Error> failure;
            for (int g = 0; g < best_of && won_a <= best_of / 2 && won_b <= best_of / 2; g++){
                if (g > 0){
                    (*pa)->new_game();
                    (*pb)->new_game();
                }
                battle.seed = spec.seed + task.game * best_of + g;
                const auto result = a_first ? run_battle(first, second, **pa, **pb, battle) : run_battle(first, second, **pb, **pa, battle);
                if (!result){
                    failure = result.error();
                    break;
                }
                turns += result->turns;
                invalid += result->invalid_choices;
                if (result->timed_out) timed_out = true;
                else if (result->winner >= 0) ((result->winner == 0) == a_first ? won_a : won_b)++;
            }

            std::lock_guard<std::mutex> lock(mutex);
            MatchResult& out = results[task.spec];
            if (failure){
                out.error = failure;
                continue;
            }
            out.turns += turns;
            out.invalid += invalid;
            if (won_a > won_b) out.wins_a++;
            else if (won_b > won_a) out.wins_b++;
            else if (timed_out) out.timeouts++;
            else out.ties++;
        }
    };

    const unsigned threads = options.threads == 0 ? std::max(1u, std::thread::hardware_concurrency()) : options.threads;
    std::vector<std::thread> pool;
    for (unsigned t = 0; t < threads; t++) pool.emplace_back(worker);
    for (std::thread& t : pool) t.join();
    return results;
}
