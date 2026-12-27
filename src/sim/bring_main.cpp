#include <unistd.h>

#include <algorithm>
#include <cstdlib>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <sstream>

#include "sim/bring_plan.hpp"
#include "sim/engine_process.hpp"
#include "sim/match.hpp"
#include "sim/paste.hpp"
#include "sim/protocol.hpp"

namespace{
    constexpr std::string_view kUsage =
        "Usage: vgc_bring [--theirs FILE] [--mine sim/teams/final.json] [--games N] [--sim-top K] [--quick] [--threads N] [--top N]\n"
        "                 [--dex sim/generated/dex.json] [--engine sim/vendor/pokemon-showdown]\n"
        "Their team is a Showdown paste read from FILE, or from standard input when --theirs is left out\n"
        "(e.g. `pbpaste | build/vgc_bring`). With --games N every choice of four, and then every lead\n"
        "pair, is also played N games in the simulator. --sim-top K plays only the K best fours by calculator\n"
        "score. --quick is --games 20 --sim-top 4, about 200 battles.";

    struct Options{
        std::string theirs;
        std::string mine = "sim/teams/final.json";
        int games = 0;
        size_t sim_top = 0;
        unsigned threads = 0;
        size_t top = 5;
        std::string dex = "sim/generated/dex.json";
        std::string engine = "sim/vendor/pokemon-showdown";
    };

    Result<Options> parse_args(int argc, char* argv[]){
        Options o;
        bool quick = false;
        for (int i = 1; i < argc; i++){
            const std::string arg = argv[i];
            if (arg == "--quick"){
                quick = true;
                continue;
            }
            if (i + 1 >= argc || arg.rfind("--", 0) != 0) return std::unexpected(Error{ErrorCode::Parse, "bad argument " + arg + ". " + std::string(kUsage)});
            i++;
            const std::string value = argv[i];
            if (arg == "--theirs") o.theirs = value;
            else if (arg == "--mine") o.mine = value;
            else if (arg == "--dex") o.dex = value;
            else if (arg == "--engine") o.engine = value;
            else if (arg == "--games" || arg == "--threads" || arg == "--top" || arg == "--sim-top"){
                char* end = nullptr;
                const long n = std::strtol(value.c_str(), &end, 10);
                if (value.empty() || *end != '\0' || n < 0) return std::unexpected(Error{ErrorCode::Parse, arg + " must be a non-negative integer, got '" + value + "'"});
                if (arg == "--games") o.games = static_cast<int>(n);
                else if (arg == "--threads") o.threads = static_cast<unsigned>(n);
                else if (arg == "--sim-top") o.sim_top = static_cast<size_t>(n);
                else o.top = static_cast<size_t>(n);
            }
            else return std::unexpected(Error{ErrorCode::Parse, "unknown option " + arg + ". " + std::string(kUsage)});
        }
        if (quick){
            if (o.games == 0) o.games = 20;
            if (o.sim_top == 0) o.sim_top = 4;
        }
        return o;
    }

    Result<std::string> read_text(const std::string& path){
        if (path.empty()){
            if (isatty(STDIN_FILENO)) std::cerr << "Paste their team (Showdown export), then press Ctrl-D:\n";
            return std::string(std::istreambuf_iterator<char>(std::cin), std::istreambuf_iterator<char>());
        }
        std::ifstream in(path);
        if (!in) return std::unexpected(Error{ErrorCode::Io, "could not open " + path});
        return std::string(std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>());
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

    std::string names(const BuildTeam& team, const std::vector<int>& order){
        std::string out;
        for (size_t k = 0; k < order.size(); k++) out += (k ? ", " : "") + team[static_cast<size_t>(order[k])].species;
        return out;
    }

    void print_option(const BuildTeam& team, const BringOption& option, size_t rank){
        std::cout << std::fixed << std::setprecision(1) << std::setw(3) << rank << ".  " << names(team, option.order);
        std::cout << "  (leads " << team[static_cast<size_t>(option.order[0])].species << " + " << team[static_cast<size_t>(option.order[1])].species << ")\n";
        std::cout << "     calculator score " << std::setprecision(2) << option.score;
        if (option.games > 0){
            const Interval iv = option.interval();
            std::cout << std::setprecision(1) << "   simulated " << 100.0 * option.wins / option.games << "% [" << 100.0 * iv.low << "-" << 100.0 * iv.high << "] over " << option.games << " games";
        }
        std::cout << '\n';
    }

    Result<void> play(const Dex& dex, const Options& o, const BuildTeam& mine, const BuildTeam& theirs, std::vector<BringOption*>& options){
        const auto packed_mine = pack_team(dex, mine);
        if (!packed_mine) return std::unexpected(packed_mine.error());
        const auto packed_theirs = pack_team(dex, theirs);
        if (!packed_theirs) return std::unexpected(packed_theirs.error());

        std::vector<MatchSpec> specs;
        for (size_t k = 0; k < options.size(); k++){
            MatchSpec spec;
            spec.a = Seat{&mine, &*packed_mine, PlayerKind::Smart, "", options[k]->order};
            spec.b = Seat{&theirs, &*packed_theirs, PlayerKind::Smart, "", {}};
            spec.games = o.games;
            spec.seed = 100 + static_cast<int>(k) * 1000;
            specs.push_back(std::move(spec));
        }
        MatchOptions match;
        match.showdown_dir = o.engine;
        match.threads = o.threads;
        const std::vector<MatchResult> results = play_matches(dex, specs, match);
        for (size_t k = 0; k < results.size(); k++){
            if (results[k].error) return std::unexpected(*results[k].error);
            options[k]->wins = results[k].score_a();
            options[k]->games = results[k].games();
        }
        return {};
    }

    Result<void> run(int argc, char* argv[]){
        const auto parsed = parse_args(argc, argv);
        if (!parsed) return std::unexpected(parsed.error());
        const Options& o = *parsed;

        const auto dex = Dex::load(o.dex);
        if (!dex) return std::unexpected(dex.error());
        const auto mine = load_team(o.mine);
        if (!mine) return std::unexpected(mine.error());
        const auto text = read_text(o.theirs);
        if (!text) return std::unexpected(text.error());
        const auto theirs = parse_paste(*dex, *text);
        if (!theirs) return std::unexpected(theirs.error());

        std::cout << "Their team:\n";
        for (const Build& b : *theirs){
            const SpeciesData* s = dex->species(b.species);
            std::cout << "  " << b.species << " @ " << b.item << (s && dex->mega_forme(*s, b.item) ? "  [can Mega]" : "") << "\n";
        }

        BringPlan plan = rank_brings(*dex, *mine, *theirs);
        std::cout << "\nYour best answer to each of theirs (calculator, damage dealt minus taken):\n";
        for (size_t j = 0; j < theirs->size(); j++){
            std::vector<std::pair<double, size_t>> ranked;
            for (size_t i = 0; i < mine->size(); i++) ranked.emplace_back(-plan.advantage[i][j], i);
            std::sort(ranked.begin(), ranked.end());
            std::cout << "  vs " << std::left << std::setw(18) << (*theirs)[j].species << std::right;
            for (size_t k = 0; k < 2 && k < ranked.size(); k++){
                std::cout << (k ? ", " : "") << (*mine)[ranked[k].second].species << " (" << std::showpos << std::fixed << std::setprecision(2) << -ranked[k].first << std::noshowpos << ")";
            }
            std::cout << '\n';
        }

        std::cout << "\nBy calculator alone, bring: " << names(*mine, plan.options.front().order) << "  (leads " << (*mine)[static_cast<size_t>(plan.options.front().order[0])].species << " + " << (*mine)[static_cast<size_t>(plan.options.front().order[1])].species << ")\n" << std::flush;
        const size_t shown = std::min(o.top, o.games > 0 && o.sim_top > 0 ? std::min(o.sim_top, plan.options.size()) : plan.options.size());
        if (o.games > 0){
            std::vector<BringOption*> all;
            for (BringOption& option : plan.options){
                if (o.sim_top > 0 && all.size() >= o.sim_top) break;
                all.push_back(&option);
            }
            std::cout << "\nPlaying " << all.size() << " choices of four, " << o.games << " games each...\n" << std::flush;
            if (auto r = play(*dex, o, *mine, *theirs, all); !r) return r;
            std::stable_sort(plan.options.begin(), plan.options.end(), [](const BringOption& a, const BringOption& b){ return a.wins / std::max(1, a.games) > b.wins / std::max(1, b.games); });
        }

        std::cout << "\nBest fours" << (o.games > 0 ? " (by simulated win rate)" : " (by calculator score)") << ":\n";
        for (size_t k = 0; k < shown; k++) print_option(*mine, plan.options[k], k + 1);

        if (o.games > 0 && !plan.options.empty()){
            const BringOption& best = plan.options.front();
            std::vector<BringOption> leads;
            for (size_t x = 0; x < best.order.size(); x++){
                for (size_t y = x + 1; y < best.order.size(); y++){
                    BringOption option;
                    option.order = {best.order[x], best.order[y]};
                    for (int p : best.order){
                        if (p != best.order[x] && p != best.order[y]) option.order.push_back(p);
                    }
                    leads.push_back(std::move(option));
                }
            }
            std::vector<BringOption*> pointers;
            for (BringOption& option : leads) pointers.push_back(&option);
            std::cout << "\nTesting every lead pair of the best four, " << o.games << " games each...\n" << std::flush;
            if (auto r = play(*dex, o, *mine, *theirs, pointers); !r) return r;
            std::stable_sort(leads.begin(), leads.end(), [](const BringOption& a, const BringOption& b){ return a.wins / std::max(1, a.games) > b.wins / std::max(1, b.games); });
            std::cout << "\nLead pairs:\n";
            for (size_t k = 0; k < leads.size(); k++){
                const Interval iv = leads[k].interval();
                std::cout << std::fixed << std::setprecision(1) << std::setw(3) << k + 1 << ".  " << (*mine)[static_cast<size_t>(leads[k].order[0])].species << " + " << (*mine)[static_cast<size_t>(leads[k].order[1])].species
                          << "   " << 100.0 * leads[k].wins / std::max(1, leads[k].games) << "% [" << 100.0 * iv.low << "-" << 100.0 * iv.high << "]\n";
            }
        }
        else{
            std::cout << "\nThe first two of each four lead. Add --games 40 to test the fours and the lead pairs in real simulated battles.\n";
        }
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
