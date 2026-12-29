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
#include "sim/match.hpp"
#include "sim/engine_process.hpp"
#include "sim/smart_player.hpp"

namespace{
    constexpr std::string_view kUsage =
        "Usage: vgc_sim <team A.json> <team B.json> [--games N] [--threads N] [--a PLAYER] [--b PLAYER]\n"
        "               [--seed N] [--bo3] [--bring-a 0,1,2,3] [--bring-b 0,1,2,3] [--no-validate] [--pick]\n"
        "               --pick = play every four and lead pair of team A against team B, best first\n"
        "               PLAYER = smart | classic | random | smart:noswitch,nodanger,nofakeout,nopreview,nospeed,noaware,nolook,noplan,noadapt (leave out any to turn it off)\n"
        "               [--dex sim/generated/dex.json] [--engine sim/vendor/pokemon-showdown]";

    struct Options{
        std::string team_a, team_b;
        int games = 20;
        unsigned threads = 0;
        std::string kind_a = "smart", kind_b = "smart";
        int seed = 1;
        std::vector<int> bring_a, bring_b;
        bool validate = true;
        bool pick = false;
        int best_of = 1;
        std::string dex = "sim/generated/dex.json";
        std::string engine = "sim/vendor/pokemon-showdown";
    };

    PlayerKind kind_of(const std::string& text){
        return text.rfind("random", 0) == 0 ? PlayerKind::Random : PlayerKind::Smart;
    }

    // "classic" is the smart player with every newer behaviour off; "smart:noswitch" turns some off
    std::string variant_of(const std::string& text){
        if (text == "classic") return "classic";
        const size_t colon = text.find(':');
        return colon == std::string::npos ? "" : text.substr(colon + 1);
    }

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
            if (arg == "--bo3"){
                o.best_of = 3;
                continue;
            }
            if (arg == "--pick"){
                o.pick = true;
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
        for (const std::string& text : {o.kind_a, o.kind_b}){
            const std::string kind = text.substr(0, text.find(':'));
            if (kind != "smart" && kind != "classic" && kind != "random") return std::unexpected(Error{ErrorCode::Parse, "player must be smart, classic or random, got '" + text + "'"});
            if (const auto f = SmartFeatures::parse(variant_of(text)); !f) return std::unexpected(f.error());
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

    // Every four of a team as bring positions, the two leads first
    std::vector<std::vector<int>> lineups(int size){
        std::vector<std::vector<int>> out;
        for (int a = 0; a < size; a++) for (int b = a + 1; b < size; b++){
            for (int c = 0; c < size; c++) for (int d = c + 1; d < size; d++){
                if (c != a && c != b && d != a && d != b) out.push_back({a, b, c, d});
            }
        }
        return out;
    }

    // team B is left to pick its own four, so this answers "what do I bring into this team"
    Result<void> pick_lineup(const Dex& dex, const BuildTeam& team, const MatchSpec& base, const MatchOptions& match){
        std::vector<MatchSpec> specs;
        for (std::vector<int>& bring : lineups(static_cast<int>(team.size()))){
            specs.push_back(base);
            specs.back().a.bring = std::move(bring);
        }
        if (specs.empty()) return std::unexpected(Error{ErrorCode::Parse, "--pick needs at least four Pokemon in team A"});
        std::cout << "playing " << specs.size() << " lineups, " << base.games << " games each" << std::endl;
        const std::vector<MatchResult> results = play_matches(dex, specs, match);

        std::vector<std::pair<double, size_t>> ranked;
        for (size_t i = 0; i < results.size(); i++){
            if (results[i].error) return std::unexpected(*results[i].error);
            ranked.emplace_back(-results[i].score_a() / results[i].games(), i);
        }
        std::sort(ranked.begin(), ranked.end());
        std::cout << std::fixed << std::setprecision(0);
        for (size_t r = 0; r < ranked.size() && r < 5; r++){
            const std::vector<int>& bring = specs[ranked[r].second].a.bring;
            const auto name = [&](int i){ return team[static_cast<size_t>(bring[static_cast<size_t>(i)])].species; };
            std::cout << r + 1 << ". " << -100.0 * ranked[r].first << "%  lead " << name(0) << " + " << name(1) << ", back " << name(2) << " + " << name(3) << '\n';
        }
        return {};
    }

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

        MatchSpec spec;
        spec.a = Seat{&*team_a, &*packed_a, kind_of(o.kind_a), variant_of(o.kind_a), o.bring_a};
        spec.b = Seat{&*team_b, &*packed_b, kind_of(o.kind_b), variant_of(o.kind_b), o.bring_b};
        spec.games = o.games;
        spec.seed = o.seed;
        MatchOptions match;
        match.showdown_dir = o.engine;
        match.format_id = battle.format_id;
        match.threads = o.threads;
        match.best_of = o.best_of;

        if (o.pick) return pick_lineup(*dex, *team_a, spec, match);

        const auto started = std::chrono::steady_clock::now();
        const MatchResult tally = play_matches(*dex, {spec}, match).front();
        if (tally.error) return std::unexpected(*tally.error);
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
