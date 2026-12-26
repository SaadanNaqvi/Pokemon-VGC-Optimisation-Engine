#include <algorithm>
#include <charconv>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <string_view>

#include "analysis/usage.hpp"
#include "common/battle_loader.hpp"
#include "analysis/stats.hpp"
#include "analysis/sets.hpp"
#include "analysis/pairs.hpp"
#include "analysis/scorer.hpp"
#include "analysis/search.hpp"
#include "analysis/bring.hpp"

namespace{
    constexpr std::string_view kUsage = "Usage: vgc_analysis [usage|matchups|pairs [top_n] | sets [top_n | pokemon [top_n]] | score <pokemon>... | search [seed pokemon]... | bring <your 6> vs <their 6>]";
    constexpr int kMinGames = 20;
    constexpr int kMinBuildGames = 20;
    constexpr int kMinPairGames = 30;
    constexpr int kMinTeamBuildGames = 30;

    [[nodiscard]]
    Result<size_t> parse_count(std::string_view text){
        size_t value = 0;
        const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || end != text.data() + text.size()){
            return std::unexpected(Error{ErrorCode::Parse, "top_n must be a non-negative integer, got '" + std::string(text) + "'"});
        }
        return value;
    }

    double percent(int part, size_t whole){
        return whole == 0 ? 0.0 : 100.0 * part / static_cast<double>(whole);
    }

    void print_usage(const UsageTable& usage, size_t sides, size_t top){
        std::vector<std::pair<std::string, UsageStats>> rows(usage.begin(), usage.end());
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b){
            return a.second.in_team != b.second.in_team ? a.second.in_team > b.second.in_team : a.first < b.first;
        });
        if (top > 0 && rows.size() > top) rows.resize(top);

        std::cout << std::left << std::setw(26) << "pokemon" << std::right << std::setw(8) << "team%" << std::setw(8) << "used%" << std::setw(8) << "lead%" << std::setw(8) << "mega%" << std::setw(8) << "win%" << std::setw(8) << "lo" << std::setw(8) << "hi" << std::setw(8) << "n" << '\n';

        std::cout << std::fixed << std::setprecision(1);
        for (const auto& [name, u] : rows){
            std::cout << std::left << std::setw(26) << name << std::right << std::setw(8) << percent(u.in_team, sides) << std::setw(8) << percent(u.used, sides) << std::setw(8) << percent(u.lead, sides) << std::setw(8) << percent(u.mega_used, static_cast<size_t>(u.used)) << std::setw(8) << 100.0 * u.win_rate() << std::setw(8) << 100.0 * u.win_interval().low << std::setw(8) << 100.0 * u.win_interval().high << std::setw(8) << u.used << '\n';
        }
    }

    std::string short_name(const std::string& name, size_t width){
        return name.size() <= width ? name : name.substr(0, width);
    }

    // Row Pokemon's win% against the column Pokemon, for the `top` most-brought Pokemon.
    void print_matchups(const MatchupTable& matchups, const UsageTable& usage, size_t top){
        std::vector<std::pair<std::string, int>> order;
        for (const auto& [name, u] : usage){
            if (u.used > 0) order.emplace_back(name, u.used);
        }
        std::sort(order.begin(), order.end(), [](const auto& a, const auto& b){
            return a.second != b.second ? a.second > b.second : a.first < b.first;
        });
        if (top > 0 && order.size() > top) order.resize(top);

        constexpr int kLabel = 20;
        constexpr int kCell = 8;
        const auto flags = std::cout.flags();
        const auto precision = std::cout.precision();

        std::cout << std::setw(kLabel) << "";
        for (const auto& [col, used] : order) std::cout << std::right << std::setw(kCell) << short_name(col, kCell - 1);
        std::cout << '\n' << std::fixed << std::setprecision(1);

        for (const auto& [row, used] : order){
            std::cout << std::left << std::setw(kLabel) << short_name(row, kLabel - 1) << std::right;
            for (const auto& [col, col_used] : order){
                const MatchupStats* cell = find_matchup(matchups, row, col);
                if (!cell || cell->games < kMinGames){
                    std::cout << std::setw(kCell) << "-";
                    continue;
                }
                std::ostringstream text;
                text << std::fixed << std::setprecision(1) << 100.0 * cell->win_rate();
                if (!cell->win_interval().contains(0.5)) text << '*';
                std::cout << std::setw(kCell) << text.str();
            }
            std::cout << '\n';
        }

        std::cout << "\nwin% of the row Pokemon vs the column Pokemon (both brought, games with a winner)." << "\n'-' = fewer than " << kMinGames << " games. The diagonal is a mirror match, so it is always 50.0."
                  << "\n* = the 95% interval excludes 50% (games from one series count as one).\n";
        std::cout.flags(flags);
        std::cout.precision(precision);
    }

    std::string join_top(const Counts& counts, size_t k, int sheets){
        std::string out;
        for (const auto& [name, n] : top_counts(counts, k)){
            if (!out.empty()) out += ", ";
            out += name + " " + std::to_string(static_cast<int>(100.0 * n / sheets + 0.5)) + "%";
        }
        return out;
    }

    void print_build(const char* label, const BuildEntry* build){
        if (!build){
            std::cout << "  " << label << ": none with " << kMinBuildGames << "+ games\n";
            return;
        }
        const Interval i = build->second.win_interval();
        std::cout << "  " << label << ": " << build->first << "\n      " << build->second.sheets << " sheets, " << build->second.games << " games, win "
                  << std::fixed << std::setprecision(1) << 100.0 * build->second.win_rate() << "% [" << 100.0 * i.low << "-" << 100.0 * i.high << "]\n";
    }

    void print_sets(const SetTable& sets, size_t top){
        std::vector<std::pair<std::string, const SetStats*>> rows;
        for (const auto& [name, stats] : sets) rows.emplace_back(name, &stats);
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b){
            return a.second->sheets != b.second->sheets ? a.second->sheets > b.second->sheets : a.first < b.first;
        });
        if (top > 0 && rows.size() > top) rows.resize(top);

        for (const auto& [name, stats] : rows){
            std::cout << name << "  (" << stats->sheets << " sheets)\n"
                      << "  items:     " << join_top(stats->items, 3, stats->sheets) << '\n'
                      << "  abilities: " << join_top(stats->abilities, 2, stats->sheets) << '\n'
                      << "  natures:   " << join_top(stats->natures, 2, stats->sheets) << '\n'
                      << "  moves:     " << join_top(stats->moves, 6, stats->sheets) << '\n';

            const BuildEntry* common = nullptr;
            for (const BuildEntry& entry : stats->builds){
                if (!common || entry.second.sheets > common->second.sheets || (entry.second.sheets == common->second.sheets && entry.first < common->first)) common = &entry;
            }
            print_build("most common", common);
            print_build("best", best_build(*stats, kMinBuildGames));
            std::cout << '\n';
        }
    }

    std::string describe_build(const std::string& key){
        std::vector<std::string> parts;
        size_t start = 0;
        for (size_t i = 0; i <= key.size(); i++){
            if (i == key.size() || key[i] == '|'){
                parts.push_back(key.substr(start, i - start));
                start = i + 1;
            }
        }
        if (parts.size() != 4) return key;
        std::string moves = parts[3];
        std::string spaced;
        for (char c : moves){
            if (c == '+') spaced += ", ";
            else spaced += c;
        }
        return parts[0] + " / " + parts[1] + " / " + parts[2] + " / " + spaced;
    }

    Result<void> print_species_sets(const SetTable& sets, const std::string& name, size_t top){
        const auto it = sets.find(name);
        if (it == sets.end()) return std::unexpected(Error{ErrorCode::Parse, "no builds for '" + name + "' (names are case sensitive, e.g. Rillaboom; only team sheet battles carry builds)"});
        const SetStats& stats = it->second;

        std::cout << name << "  (" << stats.sheets << " sheets, " << stats.builds.size() << " distinct builds)\n"
                  << "  items:     " << join_top(stats.items, 5, stats.sheets) << '\n'
                  << "  abilities: " << join_top(stats.abilities, 3, stats.sheets) << '\n'
                  << "  natures:   " << join_top(stats.natures, 3, stats.sheets) << '\n'
                  << "  moves:     " << join_top(stats.moves, 10, stats.sheets) << "\n\n";

        std::vector<const BuildEntry*> rows;
        for (const BuildEntry& entry : stats.builds) rows.push_back(&entry);
        std::sort(rows.begin(), rows.end(), [](const BuildEntry* a, const BuildEntry* b){
            return a->second.sheets != b->second.sheets ? a->second.sheets > b->second.sheets : a->first < b->first;
        });
        if (top > 0 && rows.size() > top) rows.resize(top);

        std::cout << std::right << std::setw(4) << "#" << std::setw(8) << "sheets" << std::setw(8) << "games" << std::setw(8) << "win%" << std::setw(8) << "lo" << std::setw(8) << "hi" << "  build (item / ability / nature / moves)\n"
                  << std::fixed << std::setprecision(1);
        for (size_t i = 0; i < rows.size(); i++){
            const BuildStats& b = rows[i]->second;
            const Interval iv = b.win_interval();
            std::cout << std::setw(4) << i + 1 << std::setw(8) << b.sheets << std::setw(8) << b.games;
            if (b.games == 0) std::cout << std::setw(8) << "-" << std::setw(8) << "-" << std::setw(8) << "-";
            else std::cout << std::setw(8) << 100.0 * b.win_rate() << std::setw(8) << 100.0 * iv.low << std::setw(8) << 100.0 * iv.high;
            std::cout << "  " << describe_build(rows[i]->first) << (is_mega_stone(name, build_item(rows[i]->first)) ? "  [MEGA]" : "") << '\n';
        }
        return {};
    }

    void print_pairs(const PairTable& pairs, size_t top){
        std::vector<std::pair<std::string, const PairStats*>> rows;
        for (const auto& [key, p] : pairs){
            if (p.wins + p.losses >= kMinPairGames) rows.emplace_back(key, &p);
        }
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b){
            return a.second->together != b.second->together ? a.second->together > b.second->together : a.first < b.first;
        });
        if (top > 0 && rows.size() > top) rows.resize(top);

        std::cout << std::left << std::setw(44) << "pair" << std::right << std::setw(8) << "games" << std::setw(8) << "lead%" << std::setw(8) << "win%" << std::setw(8) << "lo" << std::setw(8) << "hi" << '\n'
                  << std::fixed << std::setprecision(1);
        for (const auto& [key, p] : rows){
            const Interval i = p->win_interval();
            std::cout << std::left << std::setw(44) << key << std::right << std::setw(8) << p->together << std::setw(8) << percent(p->lead, static_cast<size_t>(p->together)) << std::setw(8) << 100.0 * p->win_rate() << std::setw(8) << 100.0 * i.low << std::setw(8) << 100.0 * i.high << '\n';
        }
        std::cout << "\nPairs brought together on one team, with at least " << kMinPairGames << " games with a winner. Win% is the whole team's, not the pair's alone.\n";
    }

    void print_score(const TeamScore& s, const TeamScorer& scorer){
        std::cout << std::fixed << std::setprecision(3)
                  << "total      " << s.total << '\n'
                  << "matchup    " << s.matchup << "   (usage-weighted best answer vs the top " << scorer.meta().size() << ", lower bound)\n"
                  << "coverage  -" << s.coverage_penalty << "   (" << s.uncovered.size() << " threats with no answer above " << static_cast<int>(100.0 * scorer.config().coverage_threshold + 0.5) << "%)\n"
                  << "synergy   " << (s.synergy < 0 ? "" : "+") << s.synergy << "   (" << s.pairs_used << " pairs with enough games)\n";
        if (!s.uncovered.empty()){
            std::cout << "\nno answer to:";
            for (const std::string& name : s.uncovered) std::cout << ' ' << name;
            std::cout << '\n';
        }
    }

    void print_search(const std::vector<ScoredTeam>& teams, const SetTable& sets){
        std::cout << std::fixed << std::setprecision(3);
        for (size_t i = 0; i < teams.size(); i++){
            const ScoredTeam& t = teams[i];
            const std::vector<ChosenBuild> builds = assign_builds(sets, t.members, kMinTeamBuildGames);

            std::cout << i + 1 << ". " << t.score.total << "  (matchup " << t.score.matchup << ", coverage -" << t.score.coverage_penalty << ", synergy " << (t.score.synergy < 0 ? "" : "+") << t.score.synergy << ")\n";
            if (i == 0){
                for (const ChosenBuild& b : builds){
                    std::cout << "   " << b.species << (b.mega ? "  [MEGA]" : "") << '\n';
                    if (!b.has_build){
                        std::cout << "      no build available (fewer than " << kMinTeamBuildGames << " games, or its item is taken)\n";
                        continue;
                    }
                    const Interval iv = b.stats.win_interval();
                    std::cout << "      " << describe_build(b.key) << "\n      " << b.stats.games << " games, win " << std::setprecision(1) << 100.0 * b.stats.win_rate() << "% [" << 100.0 * iv.low << "-" << 100.0 * iv.high << "]" << std::setprecision(3) << '\n';
                }
            }
            else{
                std::cout << "  ";
                for (const ChosenBuild& b : builds) std::cout << ' ' << b.species << (b.has_build ? "@" + b.item : "") << (b.mega ? "*" : "");
                std::cout << '\n';
            }

            int megas = 0;
            for (const ChosenBuild& b : builds) megas += b.mega;
            if (megas > 1) std::cout << "   " << megas << " Mega Stones on this team; only one Pokemon can Mega Evolve per battle.\n";
            if (!t.score.uncovered.empty()){
                std::cout << "   no answer to:";
                for (const std::string& name : t.score.uncovered) std::cout << ' ' << name;
                std::cout << '\n';
            }
            std::cout << '\n';
        }
        std::cout << "Builds are each Pokemon's best by win rate lower bound (" << kMinTeamBuildGames << "+ games), chosen so no item repeats. Every Pokemon not seeded has a build with that many games. * = holds a Mega Stone. The 4 to bring are not chosen here.\n";
    }

    void print_bring(const std::vector<BringChoice>& choices, const std::vector<BringChoice>& leads, const TeamScorer& scorer, const std::vector<std::string>& mine, const std::vector<std::string>& theirs){
        const std::vector<std::string>& best = choices.front().members;
        constexpr int kLabel = 18;
        constexpr int kCell = 9;

        std::cout << "win% (lower bound) of your Pokemon vs theirs; * = brought in the best choice\n" << std::setw(kLabel) << "";
        for (const std::string& m : mine){
            const bool brought = std::find(best.begin(), best.end(), m) != best.end();
            std::cout << std::right << std::setw(kCell) << short_name(m, kCell - 2) + (brought ? "*" : "");
        }
        std::cout << '\n' << std::fixed << std::setprecision(1);
        for (const std::string& t : theirs){
            std::cout << std::left << std::setw(kLabel) << short_name(t, kLabel - 1) << std::right;
            for (const std::string& m : mine) std::cout << std::setw(kCell) << 100.0 * scorer.matchup_value(m, t);
            std::cout << '\n';
        }
        std::cout << "(50.0 also means a mirror or fewer than " << scorer.config().min_games << " games)\n\n" << std::setprecision(3);

        for (size_t i = 0; i < choices.size(); i++){
            const BringChoice& c = choices[i];
            std::cout << i + 1 << ". " << c.score.total << "  (matchup " << c.score.matchup << ", coverage -" << c.score.coverage_penalty << ", synergy " << (c.score.synergy < 0 ? "" : "+") << c.score.synergy << ")\n   ";
            for (const std::string& m : c.members) std::cout << m << "  ";
            std::cout << '\n';
            if (!c.score.uncovered.empty()){
                std::cout << "   no answer to:";
                for (const std::string& name : c.score.uncovered) std::cout << ' ' << name;
                std::cout << '\n';
            }
        }
        std::cout << "\nleads from the best bring (their Pokemon weighted by how often they lead):\n";
        for (size_t i = 0; i < leads.size(); i++){
            const BringChoice& l = leads[i];
            std::cout << i + 1 << ". " << l.members[0] << " + " << l.members[1] << "  " << l.score.total;
            if (i == 0){
                std::cout << "   back: ";
                for (const std::string& m : choices.front().members){
                    if (std::find(l.members.begin(), l.members.end(), m) == l.members.end()) std::cout << m << ' ';
                }
            }
            std::cout << '\n';
        }
        std::cout << "\nTheir Pokemon count by how often they are normally brought. Leads are a first estimate.\n";
    }

    [[nodiscard]]
    Result<void> run(int argc, char* argv[]){
        const std::string_view cmd = argc > 1 ? argv[1] : "usage";
        if (cmd != "usage" && cmd != "matchups" && cmd != "sets" && cmd != "pairs" && cmd != "score" && cmd != "search" && cmd != "bring"){
            return std::unexpected(Error{ErrorCode::Parse, "unknown command '" + std::string(cmd) + "'. " + std::string(kUsage)});
        }

        size_t top = cmd == "usage" ? 20 : cmd == "sets" ? 15 : cmd == "pairs" ? 25 : 12;
        std::string species;
        int count_arg = 2;
        if (cmd == "sets" && argc > 2 && !parse_count(argv[2])){
            species = argv[2];
            top = 10;
            count_arg = 3;
        }
        if (cmd != "score" && cmd != "search" && cmd != "bring" && argc > count_arg){
            const auto n = parse_count(argv[count_arg]);
            if (!n) return std::unexpected(n.error());
            top = *n;
        }

        const auto battles = load_battles();
        if (!battles) return std::unexpected(battles.error());

        if (cmd == "sets"){
            const SetTable sets = compute_sets(*battles);
            if (!species.empty()) return print_species_sets(sets, species, top);
            print_sets(sets, top);
            return {};
        }

        if (cmd == "bring"){
            std::vector<std::string> mine, theirs;
            bool versus = false;
            for (int i = 2; i < argc; i++){
                if (std::string_view(argv[i]) == "vs"){
                    if (versus) return std::unexpected(Error{ErrorCode::Parse, "only one 'vs' is allowed. " + std::string(kUsage)});
                    versus = true;
                }
                else (versus ? theirs : mine).emplace_back(argv[i]);
            }
            if (!versus || mine.empty() || theirs.empty()) return std::unexpected(Error{ErrorCode::Parse, "bring needs your team, 'vs', then their team. " + std::string(kUsage)});

            const UsageTable usage = compute_usage(*battles);
            const MatchupTable matchups = compute_matchups(*battles);
            const PairTable pairs = compute_pairs(*battles);
            const TeamScorer scorer(matchups, usage, pairs);
            const auto choices = select_bring(scorer, usage, mine, theirs);
            if (!choices) return std::unexpected(choices.error());
            BringConfig lead_config;
            lead_config.bring_size = 2;
            lead_config.by_lead = true;
            const auto leads = select_bring(scorer, usage, choices->front().members, theirs, lead_config);
            if (!leads) return std::unexpected(leads.error());
            print_bring(*choices, *leads, scorer, mine, theirs);
            return {};
        }

        if (cmd == "score" || cmd == "search"){
            std::vector<std::string> names;
            for (int i = 2; i < argc; i++) names.emplace_back(argv[i]);
            if (cmd == "score" && names.empty()) return std::unexpected(Error{ErrorCode::Parse, "score needs at least one Pokemon. " + std::string(kUsage)});

            const UsageTable usage = compute_usage(*battles);
            const MatchupTable matchups = compute_matchups(*battles);
            const PairTable pairs = compute_pairs(*battles);
            const TeamScorer scorer(matchups, usage, pairs);

            if (cmd == "score"){
                for (size_t i = 0; i < names.size(); i++){
                    if (!usage.contains(names[i])) return std::unexpected(Error{ErrorCode::Parse, "unknown pokemon '" + names[i] + "' (names are case sensitive, e.g. Rillaboom)"});
                    if (std::find(names.begin(), names.begin() + static_cast<std::ptrdiff_t>(i), names[i]) != names.begin() + static_cast<std::ptrdiff_t>(i)){
                        return std::unexpected(Error{ErrorCode::Parse, "duplicate pokemon '" + names[i] + "'"});
                    }
                }
                print_score(scorer.score(names), scorer);
                return {};
            }

            const SetTable sets = compute_sets(*battles);
            SearchConfig config;
            config.seed = names;
            config.min_build_games = kMinTeamBuildGames;
            const auto teams = search_teams(scorer, usage, sets, config);
            if (!teams) return std::unexpected(teams.error());
            print_search(*teams, sets);
            return {};
        }

        if (cmd == "pairs"){
            print_pairs(compute_pairs(*battles), top);
            return {};
        }

        const UsageTable usage = compute_usage(*battles);
        if (cmd == "usage") print_usage(usage, battles->size() * 2, top);
        else print_matchups(compute_matchups(*battles), usage, top);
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
