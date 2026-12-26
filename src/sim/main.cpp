#include <atomic>
#include <charconv>
#include <chrono>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <mutex>
#include <string_view>
#include <thread>

#include "analysis/wilson.hpp"
#include "sim/battle.hpp"
#include "sim/engine_process.hpp"
#include "sim/smart_player.hpp"

namespace{
    constexpr std::string_view kUsage =
        "Usage: vgc_sim <team A.json> <team B.json> [--games N] [--threads N] [--a smart|random] [--b smart|random]\n"
        "               [--seed N] [--bring-a 0,1,2,3] [--bring-b 0,1,2,3] [--no-validate]\n"
        "               [--dex sim/generated/dex.json] [--engine sim/vendor/pokemon-showdown]";

    struct Options{
        std::string team_a, team_b;
        int games = 20;
        unsigned threads = 0;
        std::string kind_a = "smart", kind_b = "smart";
        int seed = 1;
        std::vector<int> bring_a, bring_b;
        bool validate = true;
        std::string dex = "sim/generated/dex.json";
        std::string engine = "sim/vendor/pokemon-showdown";
    };

    Result<int> parse_int(std::string_view text, const char* what){
        int value = 0;
        const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || end != text.data() + text.size()) return std::unexpected(Error{ErrorCode::Parse, std::string(what) + " must be an integer, got '" + std::string(text) + "'"});
        return value;
    }

    Result<std::vector<int>> parse_bring(std::string_view text){
        std::vector<int> out;
        for (const std::string& part : split(text, ',')){
            const auto v = parse_int(part, "bring");
            if (!v) return std::unexpected(v.error());
            out.push_back(*v);
        }
        if (out.size() != 4) return std::unexpected(Error{ErrorCode::Parse, "bring needs four positions, like 0,1,2,3"});
        return out;
    }

    Result<Options> parse_args(int argc, char* argv[]){
        Options o;
        std::vector<std::string> positional;
        for (int i = 1; i < argc; i++){
            const std::string arg = argv[i];
            const auto value = [&]() -> Result<std::string>{
                if (i + 1 >= argc) return std::unexpected(Error{ErrorCode::Parse, arg + " needs a value. " + std::string(kUsage)});
                i++;
                return std::string(argv[i]);
            };
            if (arg == "--no-validate"){
                o.validate = false;
                continue;
            }
            if (arg.rfind("--", 0) != 0){
                positional.push_back(arg);
                continue;
            }
            const auto v = value();
            if (!v) return std::unexpected(v.error());
            if (arg == "--games" || arg == "--threads" || arg == "--seed"){
                const auto n = parse_int(*v, arg.c_str());
                if (!n) return std::unexpected(n.error());
                if (arg == "--games") o.games = *n;
                else if (arg == "--threads") o.threads = static_cast<unsigned>(std::max(1, *n));
                else o.seed = *n;
            }
            else if (arg == "--a") o.kind_a = *v;
            else if (arg == "--b") o.kind_b = *v;
            else if (arg == "--dex") o.dex = *v;
            else if (arg == "--engine") o.engine = *v;
            else if (arg == "--bring-a" || arg == "--bring-b"){
                auto bring = parse_bring(*v);
                if (!bring) return std::unexpected(bring.error());
                (arg == "--bring-a" ? o.bring_a : o.bring_b) = std::move(*bring);
            }
            else return std::unexpected(Error{ErrorCode::Parse, "unknown option " + arg + ". " + std::string(kUsage)});
        }
        if (positional.size() != 2) return std::unexpected(Error{ErrorCode::Parse, "need two team files. " + std::string(kUsage)});
        for (const std::string& kind : {o.kind_a, o.kind_b}){
            if (kind != "smart" && kind != "random") return std::unexpected(Error{ErrorCode::Parse, "player must be smart or random, got '" + kind + "'"});
        }
        if (o.games < 1) return std::unexpected(Error{ErrorCode::Parse, "--games must be at least 1"});
        o.team_a = positional[0];
        o.team_b = positional[1];
        if (o.threads == 0) o.threads = std::max(1u, std::thread::hardware_concurrency());
        return o;
    }

    Result<BuildTeam> load_team(const std::string& path){
        std::ifstream in(path);
        if (!in) return std::unexpected(Error{ErrorCode::Io, "could not open " + path});
        try{
            return ojson::parse(in).get<BuildTeam>();
        }
        catch (const std::exception& e){
            return std::unexpected(Error{ErrorCode::Parse, "bad team file " + path + ": " + e.what()});
        }
    }

    Result<std::unique_ptr<Player>> make_player(const std::string& kind, const Dex& dex, const BuildTeam& mine, const BuildTeam& theirs, const std::vector<int>& bring, std::uint64_t seed){
        if (kind == "random") return std::make_unique<RandomPlayer>(seed);
        auto smart = SmartPlayer::create(dex, mine, theirs, bring);
        if (!smart) return std::unexpected(smart.error());
        return std::unique_ptr<Player>(std::move(*smart));
    }

    struct Tally{
        int wins_a = 0, wins_b = 0, ties = 0, timeouts = 0, invalid = 0, turns = 0;
        int units = 0;
    };

    Result<void> run(int argc, char* argv[]){
        const auto parsed = parse_args(argc, argv);
        if (!parsed) return std::unexpected(parsed.error());
        const Options& o = *parsed;

        const auto dex = Dex::load(o.dex);
        if (!dex) return std::unexpected(dex.error());
        const auto team_a = load_team(o.team_a);
        if (!team_a) return std::unexpected(team_a.error());
        const auto team_b = load_team(o.team_b);
        if (!team_b) return std::unexpected(team_b.error());
        const auto packed_a = pack_team(*dex, *team_a);
        if (!packed_a) return std::unexpected(packed_a.error());
        const auto packed_b = pack_team(*dex, *team_b);
        if (!packed_b) return std::unexpected(packed_b.error());

        BattleOptions battle;
        battle.showdown_dir = o.engine;
        if (o.validate){
            if (auto r = validate_team(o.engine, battle.format_id, *packed_a); !r) return std::unexpected(Error{r.error().code, "team A: " + r.error().message});
            if (auto r = validate_team(o.engine, battle.format_id, *packed_b); !r) return std::unexpected(Error{r.error().code, "team B: " + r.error().message});
            std::cout << "both teams are legal in " << battle.format_id << '\n';
        }

        std::atomic<int> next{0};
        std::mutex mutex;
        Tally tally;
        std::optional<Error> failure;

        const auto worker = [&](){
            while (true){
                const int game = next.fetch_add(1);
                if (game >= o.games) return;
                {
                    std::lock_guard<std::mutex> lock(mutex);
                    if (failure) return;
                }

                // A plays the first seat in even games and the second in odd ones
                const bool a_first = game % 2 == 0;
                const auto pa = make_player(o.kind_a, *dex, *team_a, *team_b, o.bring_a, static_cast<std::uint64_t>(o.seed) * 1000 + static_cast<std::uint64_t>(game) * 2);
                const auto pb = make_player(o.kind_b, *dex, *team_b, *team_a, o.bring_b, static_cast<std::uint64_t>(o.seed) * 1000 + static_cast<std::uint64_t>(game) * 2 + 1);
                if (!pa || !pb){
                    std::lock_guard<std::mutex> lock(mutex);
                    failure = !pa ? pa.error() : pb.error();
                    return;
                }

                BattleOptions options = battle;
                options.seed = o.seed + game;
                const auto result = a_first ? run_battle(*packed_a, *packed_b, **pa, **pb, options) : run_battle(*packed_b, *packed_a, **pb, **pa, options);

                std::lock_guard<std::mutex> lock(mutex);
                if (!result){
                    failure = result.error();
                    return;
                }
                tally.turns += result->turns;
                tally.invalid += result->invalid_choices;
                if (result->timed_out) tally.timeouts++;
                else if (result->winner < 0) tally.ties++;
                else if ((result->winner == 0) == a_first) tally.wins_a++;
                else tally.wins_b++;
            }
        };

        const auto started = std::chrono::steady_clock::now();
        std::vector<std::thread> threads;
        for (unsigned t = 0; t < o.threads; t++) threads.emplace_back(worker);
        for (std::thread& t : threads) t.join();
        if (failure) return std::unexpected(*failure);
        const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();

        const int decided = tally.wins_a + tally.wins_b;
        const Interval interval = wilson_interval(tally.wins_a + 0.5 * tally.ties, decided + tally.ties);
        std::cout << std::fixed << std::setprecision(1)
                  << "A (" << o.kind_a << ") " << tally.wins_a << "  B (" << o.kind_b << ") " << tally.wins_b << "  ties " << tally.ties << "  timeouts " << tally.timeouts << '\n'
                  << "A wins " << 100.0 * (tally.wins_a + 0.5 * tally.ties) / std::max(1, decided + tally.ties) << "%  [" << 100.0 * interval.low << "-" << 100.0 * interval.high << "]  over " << decided + tally.ties << " games\n"
                  << "avg " << static_cast<double>(tally.turns) / o.games << " turns, " << tally.invalid << " invalid choices, " << o.games / seconds << " games/s on " << o.threads << " threads\n";
        return {};
    }
}

int main(int argc, char* argv[]){
    if (const auto r = run(argc, argv); !r){
        std::cerr << "error: " << r.error().message << '\n';
        return 1;
    }
    return 0;
}
