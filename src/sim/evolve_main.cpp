#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <string_view>

#include "analysis/pairs.hpp"
#include "analysis/stats.hpp"
#include "common/battle_loader.hpp"
#include "sim/engine_process.hpp"
#include "sim/evolve.hpp"
#include "sim/paste.hpp"
#include "sim/protocol.hpp"
#include "sim/team_pool.hpp"

namespace{
    constexpr std::string_view kUsage =
        "Usage: vgc_evolve [--population N] [--generations N] [--gauntlet N] [--hall N] [--games N] [--final-games N]\n"
        "                  [--results N] [--min-used N] [--random F] [--seed N] [--threads N] [--out DIR]\n"
        "                  [--no-validate] [--bo1] [--opponent FILE]... [--synthetic] [--dex sim/generated/dex.json] [--engine sim/vendor/pokemon-showdown]";

    struct Options{
        EvolveConfig config;
        std::string out = "sim/generated/evolved";
        std::string dex = "sim/generated/dex.json";
        std::string engine = "sim/vendor/pokemon-showdown";
        std::vector<std::string> opponents;
        bool synthetic = false;
    };

    Result<double> parse_number(std::string_view text, const std::string& what){
        const std::string copy(text);
        char* end = nullptr;
        const double value = std::strtod(copy.c_str(), &end);
        if (copy.empty() || end != copy.c_str() + copy.size()) return std::unexpected(Error{ErrorCode::Parse, what + " must be a number, got '" + std::string(text) + "'"});
        return value;
    }

    Result<Options> parse_args(int argc, char* argv[]){
        Options o;
        for (int i = 1; i < argc; i++){
            const std::string arg = argv[i];
            if (arg == "--no-validate"){
                o.config.validate = false;
                continue;
            }
            if (arg == "--bo1"){
                o.config.best_of = 1;
                continue;
            }
            if (arg == "--synthetic"){
                o.synthetic = true;
                continue;
            }
            if (arg.rfind("--", 0) != 0 || i + 1 >= argc) return std::unexpected(Error{ErrorCode::Parse, "bad argument " + arg + ". " + std::string(kUsage)});
            i++;
            const std::string value = argv[i];
            if (arg == "--out") o.out = value;
            else if (arg == "--dex") o.dex = value;
            else if (arg == "--engine") o.engine = value;
            else if (arg == "--opponent") o.opponents.push_back(value);
            else{
                const auto n = parse_number(value, arg);
                if (!n) return std::unexpected(n.error());
                EvolveConfig& c = o.config;
                if (arg == "--population") c.population = static_cast<size_t>(*n);
                else if (arg == "--generations") c.generations = static_cast<int>(*n);
                else if (arg == "--gauntlet") c.gauntlet_size = static_cast<size_t>(*n);
                else if (arg == "--hall") c.hall_size = static_cast<size_t>(*n);
                else if (arg == "--games") c.games_per_opponent = static_cast<int>(*n);
                else if (arg == "--final-games") c.final_games = static_cast<int>(*n);
                else if (arg == "--results") c.results = static_cast<size_t>(*n);
                else if (arg == "--min-used") c.min_used = static_cast<int>(*n);
                else if (arg == "--random") c.random_fraction = *n;
                else if (arg == "--seed") c.seed = static_cast<int>(*n);
                else if (arg == "--threads") c.threads = static_cast<unsigned>(*n);
                else return std::unexpected(Error{ErrorCode::Parse, "unknown option " + arg + ". " + std::string(kUsage)});
            }
        }
        EvolveConfig& c = o.config;
        if (c.population < 4 || c.generations < 0 || c.gauntlet_size < 1 || c.games_per_opponent < 2 || c.final_games < 2 || c.results < 1){
            return std::unexpected(Error{ErrorCode::Parse, "population needs 4+, games and final-games 2+ (so both seats are played), gauntlet and results 1+. " + std::string(kUsage)});
        }
        c.showdown_dir = o.engine;
        return o;
    }

    Result<void> write_text(const std::filesystem::path& path, const std::string& text){
        std::ofstream out(path);
        if (!out) return std::unexpected(Error{ErrorCode::Io, "could not write " + path.string()});
        out << text;
        return {};
    }

    // A team file: the JSON the tools write, or a Showdown paste
    Result<BuildTeam> load_opponent(const Dex& dex, const std::string& path){
        std::ifstream in(path);
        if (!in) return std::unexpected(Error{ErrorCode::Io, "could not open " + path});
        const std::string text((std::istreambuf_iterator<char>(in)), std::istreambuf_iterator<char>());
        const size_t first = text.find_first_not_of(" \t\r\n");
        if (first == std::string::npos || text[first] != '[') return parse_paste(dex, text);
        try{
            return ojson::parse(text).get<BuildTeam>();
        }
        catch (const std::exception& e){
            return std::unexpected(Error{ErrorCode::Parse, "bad team file " + path + ": " + e.what()});
        }
    }

    void print_team(const Dex& dex, const BuildTeam& team){
        for (const Build& b : team){
            const SpeciesData* species = dex.species(b.species);
            const bool mega = species && dex.mega_forme(*species, b.item);
            std::cout << "    " << b.species << " @ " << b.item << (mega ? "  [MEGA]" : "") << " / " << b.ability << " / " << b.nature << " / ";
            for (size_t i = 0; i < b.moves.size(); i++) std::cout << (i ? ", " : "") << b.moves[i];
            std::cout << '\n';
        }
    }

    Result<void> run(int argc, char* argv[]){
        const auto parsed = parse_args(argc, argv);
        if (!parsed) return std::unexpected(parsed.error());
        const Options& o = *parsed;

        const auto dex = Dex::load(o.dex);
        if (!dex) return std::unexpected(dex.error());
        const auto roster = load_roster();
        if (!roster) return std::unexpected(roster.error());
        EvolveConfig config = o.config;
        config.allowed_species = *roster;
        const auto battles = load_battles();
        if (!battles) return std::unexpected(battles.error());

        const UsageTable usage = compute_usage(*battles);
        const MatchupTable matchups = compute_matchups(*battles);
        const PairTable pairs = compute_pairs(*battles);
        const SetTable sets = compute_sets(*battles);
        const TeamScorer scorer(matchups, usage, pairs);

        if (!o.synthetic) config.gauntlet = real_gauntlet(*dex, *battles, config.gauntlet_size, config.allowed_species);
        std::cout << config.gauntlet.size() << " real replay teams in the gauntlet" << (config.gauntlet.empty() ? " (using teams built from usage data)" : "") << '\n';
        if (!o.opponents.empty() && config.gauntlet.empty()){
            auto built = make_gauntlet(*dex, usage, sets, scorer, config);
            if (!built) return std::unexpected(built.error());
            config.gauntlet = std::move(*built);
        }
        for (const std::string& path : o.opponents){
            auto team = load_opponent(*dex, path);
            if (!team) return std::unexpected(team.error());
            config.gauntlet.push_back(std::move(*team));
        }

        std::cout << "population " << config.population << ", " << config.generations << " generations, " << config.games_per_opponent << " games per opponent per round, " << roster->size() << " species allowed by the regulation"
                  << (config.validate ? ", every team checked by the format validator" : ", validator off") << (config.best_of > 1 ? ", games are Bo3 series" : "") << '\n';
        const auto result = evolve(*dex, usage, sets, scorer, config, [](const GenerationReport& r){
            std::cout << std::fixed << std::setprecision(1)
                      << "generation " << std::setw(2) << r.generation << ": best " << 100.0 * r.best_rate << "% over " << r.best_games << " games, population mean " << 100.0 * r.mean_rate
                      << "%, gauntlet " << r.seeds << "+" << r.champions << ", " << r.evaluated << " teams tried (" << r.rejected << " refused), " << r.total_games << " games, " << r.seconds << "s" << std::endl;
        });
        if (!result) return std::unexpected(result.error());

        std::filesystem::create_directories(o.out);
        std::cout << "\nfinal gauntlet (" << result->gauntlet.size() << " teams; champions are earlier evolved leaders):\n";
        for (size_t g = 0; g < result->gauntlet.size(); g++){
            const size_t index = static_cast<size_t>(result->gauntlet[g]);
            std::cout << "  " << g + 1 << ":";
            for (const Build& b : result->opponents[index]) std::cout << ' ' << b.species;
            std::cout << '\n';
            if (auto w = write_text(std::filesystem::path(o.out) / ("gauntlet_" + std::to_string(g + 1) + ".json"), ojson(result->opponents[index]).dump(2)); !w) return w;
        }
        if (auto w = write_text(std::filesystem::path(o.out) / "opponents.json", ojson(result->opponents).dump()); !w) return w;

        std::cout << "\nbest teams, ranked by the low end of the win interval against the final gauntlet:\n";
        for (size_t i = 0; i < result->best.size(); i++){
            const Individual& ind = result->best[i];
            const Interval interval = ind.win_interval();
            std::cout << std::fixed << std::setprecision(1) << "\n" << i + 1 << ". " << 100.0 * ind.win_rate() << "%  [" << 100.0 * interval.low << "-" << 100.0 * interval.high << "]  over " << ind.games << " games, born in generation " << ind.born << '\n';
            print_team(*dex, ind.team);

            const std::filesystem::path path = std::filesystem::path(o.out) / ("team_" + std::to_string(i + 1) + ".json");
            if (auto w = write_text(path, ojson(ind.team).dump(2)); !w) return w;
            if (config.validate){
                const auto packed = pack_team(*dex, ind.team);
                if (!packed) return std::unexpected(packed.error());
                const auto legal = validate_team(o.engine, config.format_id, *packed);
                std::cout << "    " << (legal ? "legal in " + config.format_id : "NOT LEGAL: " + legal.error().message) << '\n';
            }
        }

        std::string lines;
        for (const Individual& ind : result->history){
            ojson vs = ojson::object();
            for (const auto& [opponent, record] : ind.record) vs[std::to_string(opponent)] = {record.wins, record.games};
            ojson row = {{"team", ind.team}, {"games", ind.games}, {"wins", ind.wins}, {"born", ind.born}, {"vs", vs}};
            lines += row.dump() + "\n";
        }
        if (auto w = write_text(std::filesystem::path(o.out) / "history.jsonl", lines); !w) return w;
        std::cout << "\nteams are in " << o.out << "/team_N.json (play them with vgc_sim); every team tried is in history.jsonl, with its record against each opponent in opponents.json (by index)\n";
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
