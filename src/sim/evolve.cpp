#include "sim/evolve.hpp"

#include <algorithm>
#include <atomic>
#include <chrono>
#include <mutex>
#include <random>
#include <set>
#include <thread>

#include "analysis/search.hpp"
#include "sim/engine_process.hpp"
#include "sim/match.hpp"
#include "sim/protocol.hpp"
#include "sim/team_pool.hpp"

namespace{
    size_t overlap(const BuildTeam& a, const BuildTeam& b){
        size_t shared = 0;
        for (const Build& x : a){
            for (const Build& y : b){
                if (x.species == y.species) shared++;
            }
        }
        return shared;
    }

    struct Job{
        size_t who;
        int opponent;
        int games;
    };

    class Evolution{
        public:
            Evolution(const Dex& dex, const EvolveConfig& config, std::vector<BuildTeam> seeds) : dex_(dex), config_(config), rng_(static_cast<std::uint64_t>(config.seed)){
                for (BuildTeam& team : seeds) add_opponent(std::move(team));
                seed_count_ = opponents_.size();
                options_.showdown_dir = config.showdown_dir;
                options_.format_id = config.format_id;
                options_.threads = config.threads;
                options_.best_of = config.best_of;
            }

            [[nodiscard]]
            Result<EvolveResult> run(const BuildPool& pool, const ProgressFn& progress){
                const auto started = std::chrono::steady_clock::now();

                drop_illegal_seeds();
                if (active_.empty()) return std::unexpected(Error{ErrorCode::Format, "no gauntlet team passed the format validator"});

                std::vector<size_t> population;
                for (int round = 0; round < 8 && population.size() < config_.population; round++){
                    std::vector<size_t> fresh;
                    int guard = 0;
                    while (fresh.size() + population.size() < config_.population && guard++ < static_cast<int>(config_.population) * 20){
                        auto team = pool.random_team(rng_, config_.random_fraction);
                        if (team) add(std::move(*team), 0, fresh);
                    }
                    validate(fresh);
                    for (size_t i : fresh){
                        if (!all_[i].failed) population.push_back(i);
                    }
                }
                if (population.empty()) return std::unexpected(Error{ErrorCode::Format, "could not build any legal random team"});

                if (auto r = evaluate(top_up(population, config_.games_per_opponent)); !r) return std::unexpected(r.error());
                sort_by_fitness(population);
                report(0, population, started, progress);

                for (int generation = 1; generation <= config_.generations; generation++){
                    add_champions(population);
                    if (auto r = evaluate(top_up(population, config_.games_per_opponent)); !r) return std::unexpected(r.error());
                    retire_beaten(population);
                    sort_by_fitness(population);

                    const size_t refresh = std::max<size_t>(1, config_.population / 4);
                    std::vector<Job> extra;
                    for (size_t k = 0; k < std::min(refresh, population.size()); k++){
                        for (int opp : active_){
                            if (!same_team(population[k], opp)) extra.push_back({population[k], opp, config_.games_per_opponent});
                        }
                    }
                    if (auto r = evaluate(extra); !r) return std::unexpected(r.error());

                    std::vector<size_t> children;
                    const size_t wanted = std::max<size_t>(1, config_.population / 2);
                    int tries = 0;
                    while (children.size() < wanted && tries++ < static_cast<int>(wanted) * 30){
                        auto child = breed(pool, population);
                        if (child) add(std::move(*child), generation, children);
                    }
                    validate(children);
                    children.erase(std::remove_if(children.begin(), children.end(), [&](size_t i){ return all_[i].failed; }), children.end());
                    if (auto r = evaluate(top_up(children, config_.games_per_opponent)); !r) return std::unexpected(r.error());

                    for (size_t c : children) population.push_back(c);
                    sort_by_fitness(population);
                    if (population.size() > config_.population) population.resize(config_.population);
                    report(generation, population, started, progress);
                }

                add_champions(population);
                const size_t finalists = std::min(population.size(), std::max<size_t>(config_.results * 2, config_.results));
                population.resize(finalists);
                if (auto r = evaluate(top_up(population, config_.final_games)); !r) return std::unexpected(r.error());

                std::vector<Individual> ranked;
                for (size_t i : population){
                    Individual ind = all_[i];
                    ind.wins = 0;
                    ind.games = 0;
                    for (int opp : active_){
                        const auto it = ind.record.find(opp);
                        if (it == ind.record.end()) continue;
                        ind.wins += it->second.wins;
                        ind.games += it->second.games;
                    }
                    ranked.push_back(std::move(ind));
                }
                std::sort(ranked.begin(), ranked.end(), [](const Individual& a, const Individual& b){
                    return a.win_interval().low > b.win_interval().low;
                });
                if (ranked.size() > config_.results) ranked.resize(config_.results);

                EvolveResult result;
                result.opponents = opponents_;
                result.gauntlet = active_;
                result.best = std::move(ranked);
                result.history = std::move(all_);
                result.total_games = total_games_;
                result.rejected = rejected_;
                return result;
            }

        private:
            int add_opponent(BuildTeam team){
                opponent_keys_.push_back(team_key(team));
                opponent_packed_.push_back(pack_team(dex_, team).value_or(""));
                opponents_.push_back(std::move(team));
                active_.push_back(static_cast<int>(opponents_.size()) - 1);
                return static_cast<int>(opponents_.size()) - 1;
            }

            [[nodiscard]]
            bool same_team(size_t who, int opponent) const{
                return team_key(all_[who].team) == opponent_keys_[static_cast<size_t>(opponent)];
            }

            // Runs the format validator over teams in parallel and marks the refused ones failed
            void run_validator(const std::vector<const BuildTeam*>& teams, std::vector<bool>& refused){
                refused.assign(teams.size(), false);
                if (!config_.validate) return;
                std::atomic<size_t> next{0};
                const unsigned threads = config_.threads == 0 ? std::max(1u, std::thread::hardware_concurrency()) : config_.threads;
                std::vector<std::thread> pool;
                for (unsigned t = 0; t < threads; t++){
                    pool.emplace_back([&](){
                        while (true){
                            const size_t i = next.fetch_add(1);
                            if (i >= teams.size()) return;
                            const auto packed = pack_team(dex_, *teams[i]);
                            refused[i] = !packed || !validate_team(config_.showdown_dir, config_.format_id, *packed);
                        }
                    });
                }
                for (std::thread& t : pool) t.join();
            }

            void validate(const std::vector<size_t>& who){
                std::vector<const BuildTeam*> teams;
                for (size_t i : who) teams.push_back(&all_[i].team);
                std::vector<bool> refused;
                run_validator(teams, refused);
                for (size_t k = 0; k < who.size(); k++){
                    if (!refused[k]) continue;
                    all_[who[k]].failed = true;
                    rejected_++;
                }
            }

            void drop_illegal_seeds(){
                std::vector<const BuildTeam*> teams;
                for (int opp : active_) teams.push_back(&opponents_[static_cast<size_t>(opp)]);
                std::vector<bool> refused;
                run_validator(teams, refused);
                std::vector<int> kept;
                for (size_t k = 0; k < active_.size(); k++){
                    if (refused[k]) rejected_++;
                    else kept.push_back(active_[k]);
                }
                active_ = kept;
            }

            [[nodiscard]]
            double fitness(const Individual& ind) const{
                double wins = 0;
                int games = 0;
                for (int opp : active_){
                    const auto it = ind.record.find(opp);
                    if (it == ind.record.end()) continue;
                    wins += it->second.wins;
                    games += it->second.games;
                }
                const double prior = static_cast<double>(active_.size()) * config_.games_per_opponent;
                return (wins + 0.5 * prior) / (games + prior);
            }

            [[nodiscard]]
            std::pair<double, int> current_record(const Individual& ind) const{
                double wins = 0;
                int games = 0;
                for (int opp : active_){
                    const auto it = ind.record.find(opp);
                    if (it == ind.record.end()) continue;
                    wins += it->second.wins;
                    games += it->second.games;
                }
                return {wins, games};
            }

            void sort_by_fitness(std::vector<size_t>& indices) const{
                std::stable_sort(indices.begin(), indices.end(), [&](size_t a, size_t b){ return fitness(all_[a]) > fitness(all_[b]); });
            }

            void add(BuildTeam team, int born, std::vector<size_t>& into){
                if (!seen_.insert(team_key(team)).second) return;
                Individual ind;
                ind.team = std::move(team);
                ind.born = born;
                packed_.push_back(pack_team(dex_, ind.team).value_or(""));
                all_.push_back(std::move(ind));
                into.push_back(all_.size() - 1);
            }

            // Games each team still needs to have `target` against every current opponent
            [[nodiscard]]
            std::vector<Job> top_up(const std::vector<size_t>& who, int target) const{
                std::vector<Job> jobs;
                for (size_t i : who){
                    for (int opp : active_){
                        if (same_team(i, opp)) continue;
                        const auto it = all_[i].record.find(opp);
                        const int have = it == all_[i].record.end() ? 0 : it->second.games;
                        if (have < target) jobs.push_back({i, opp, target - have});
                    }
                }
                return jobs;
            }

            [[nodiscard]]
            size_t champion_count() const{
                size_t champions = 0;
                for (int opp : active_){
                    if (static_cast<size_t>(opp) >= seed_count_) champions++;
                }
                return champions;
            }

            void drop_oldest_champion(){
                for (size_t k = 0; k < active_.size(); k++){
                    if (static_cast<size_t>(active_[k]) >= seed_count_){
                        active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(k));
                        return;
                    }
                }
            }

            // A near copy of a champion (five or more shared Pokemon) takes its place
            void add_champion(const BuildTeam& team){
                const std::string key = team_key(team);
                if (std::find(opponent_keys_.begin(), opponent_keys_.end(), key) != opponent_keys_.end()) return;
                for (size_t k = 0; k < active_.size(); k++){
                    const size_t opp = static_cast<size_t>(active_[k]);
                    if (opp >= seed_count_ && overlap(team, opponents_[opp]) >= 5){
                        active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(k));
                        add_opponent(team);
                        return;
                    }
                }
                if (champion_count() >= config_.hall_size) drop_oldest_champion();
                add_opponent(team);
            }

            // The overall leader joins, and so does the best team from a different family (at most
            // three Pokemon in common with every champion), so the gauntlet is not one lineage.
            void add_champions(const std::vector<size_t>& sorted){
                if (sorted.empty()) return;
                add_champion(all_[sorted.front()].team);
                for (size_t i : sorted){
                    const BuildTeam& team = all_[i].team;
                    const bool different = std::all_of(active_.begin(), active_.end(), [&](int opp){
                        return static_cast<size_t>(opp) < seed_count_ || overlap(team, opponents_[static_cast<size_t>(opp)]) <= 3;
                    });
                    if (different){
                        add_champion(team);
                        return;
                    }
                }
            }

            // An opponent the population beats nine games in ten teaches nothing, so seeds are
            // dropped, except that two always stay as anchors against the gauntlet drifting.
            void retire_beaten(const std::vector<size_t>& population){
                for (size_t k = active_.size(); k-- > 0;){
                    const int opp = active_[k];
                    const size_t seeds = static_cast<size_t>(std::count_if(active_.begin(), active_.end(), [&](int o){ return static_cast<size_t>(o) < seed_count_; }));
                    if (static_cast<size_t>(opp) >= seed_count_ || seeds <= 2) continue;
                    double wins = 0;
                    int games = 0;
                    for (size_t i : population){
                        const auto it = all_[i].record.find(opp);
                        if (it == all_[i].record.end()) continue;
                        wins += it->second.wins;
                        games += it->second.games;
                    }
                    if (games >= static_cast<int>(population.size()) * config_.games_per_opponent && wins / games >= 0.9) active_.erase(active_.begin() + static_cast<std::ptrdiff_t>(k));
                }
            }

            [[nodiscard]]
            size_t tournament(const std::vector<size_t>& population, size_t pool_size){
                size_t best = std::uniform_int_distribution<size_t>(0, pool_size - 1)(rng_);
                for (int i = 0; i < 2; i++){
                    const size_t other = std::uniform_int_distribution<size_t>(0, pool_size - 1)(rng_);
                    if (fitness(all_[population[other]]) > fitness(all_[population[best]])) best = other;
                }
                return best;
            }

            [[nodiscard]]
            std::optional<BuildTeam> breed(const BuildPool& pool, const std::vector<size_t>& sorted){
                const size_t limit = std::min(std::max<size_t>(2, sorted.size() / 2), sorted.size());
                const double roll = std::uniform_real_distribution<double>(0.0, 1.0)(rng_);
                if (roll < 0.1) return pool.random_team(rng_, config_.random_fraction);

                const BuildTeam& a = all_[sorted[tournament(sorted, limit)]].team;
                if (roll < 0.35 && limit > 1){
                    const BuildTeam& b = all_[sorted[tournament(sorted, limit)]].team;
                    auto child = pool.crossover(a, b, rng_);
                    if (child) return pool.mutate(*child, rng_, config_.random_fraction);
                }
                return pool.mutate(a, rng_, config_.random_fraction);
            }

            [[nodiscard]]
            Result<void> evaluate(const std::vector<Job>& jobs){
                std::vector<MatchSpec> specs;
                for (const Job& job : jobs){
                    MatchSpec spec;
                    spec.a = Seat{&all_[job.who].team, &packed_[job.who], PlayerKind::Smart, "", {}};
                    spec.b = Seat{&opponents_[static_cast<size_t>(job.opponent)], &opponent_packed_[static_cast<size_t>(job.opponent)], PlayerKind::Smart, "", {}};
                    spec.games = job.games;
                    spec.seed = static_cast<int>(rng_() % 1000000);
                    specs.push_back(std::move(spec));
                }

                const std::vector<MatchResult> results = play_matches(dex_, specs, options_);
                for (size_t k = 0; k < results.size(); k++){
                    Individual& ind = all_[jobs[k].who];
                    if (results[k].error){
                        ind.failed = true;
                        continue;
                    }
                    Record& record = ind.record[jobs[k].opponent];
                    record.wins += results[k].score_a();
                    record.games += results[k].games();
                    ind.wins += results[k].score_a();
                    ind.games += results[k].games();
                    total_games_ += results[k].games();
                }
                return {};
            }

            void report(int generation, const std::vector<size_t>& population, std::chrono::steady_clock::time_point started, const ProgressFn& progress) const{
                if (!progress) return;
                GenerationReport r;
                r.generation = generation;
                r.evaluated = all_.size();
                r.total_games = total_games_;
                r.seeds = static_cast<size_t>(std::count_if(active_.begin(), active_.end(), [&](int o){ return static_cast<size_t>(o) < seed_count_; }));
                r.champions = active_.size() - r.seeds;
                r.rejected = rejected_;
                double sum = 0;
                const Individual* best = nullptr;
                for (size_t i : population){
                    const auto [wins, games] = current_record(all_[i]);
                    sum += games == 0 ? 0.0 : wins / games;
                    if (!best || fitness(all_[i]) > fitness(*best)) best = &all_[i];
                }
                if (best){
                    const auto [wins, games] = current_record(*best);
                    r.best_rate = games == 0 ? 0.0 : wins / games;
                    r.best_games = games;
                }
                r.mean_rate = population.empty() ? 0.0 : sum / static_cast<double>(population.size());
                r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
                progress(r);
            }

            const Dex& dex_;
            EvolveConfig config_;
            std::vector<BuildTeam> opponents_;
            std::vector<std::string> opponent_keys_;
            std::vector<std::string> opponent_packed_;
            std::vector<int> active_;
            size_t seed_count_ = 0;
            MatchOptions options_;
            std::mt19937_64 rng_;
            std::vector<Individual> all_;
            std::vector<std::string> packed_;
            std::set<std::string> seen_;
            int total_games_ = 0;
            size_t rejected_ = 0;
    };
}

Result<std::vector<BuildTeam>> make_gauntlet(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config){
    std::vector<std::pair<std::string, int>> order;
    for (const auto& [name, stats] : usage){
        if (stats.used >= config.min_used) order.emplace_back(name, stats.used);
    }
    std::sort(order.begin(), order.end(), [](const auto& a, const auto& b){
        return a.second != b.second ? a.second > b.second : a.first < b.first;
    });

    const std::set<std::string>* allowed = config.allowed_species.empty() ? nullptr : &config.allowed_species;
    std::vector<BuildTeam> gauntlet;
    for (const auto& [name, used] : order){
        if (gauntlet.size() >= config.gauntlet_size) break;
        SearchConfig search;
        search.seed = {name};
        search.results = 1;
        search.min_build_games = config.min_build_games;
        const auto teams = search_teams(scorer, usage, sets, search);
        if (!teams || teams->empty()) continue;

        const std::vector<ChosenBuild> chosen = assign_builds(sets, teams->front().members, config.min_build_games);
        BuildTeam team;
        for (const ChosenBuild& c : chosen){
            if (!c.has_build) break;
            auto build = build_from_key(c.species, c.key);
            if (!build) break;
            team.push_back(std::move(*build));
        }
        if (team.size() != chosen.size() || !legal_team(dex, team, allowed)) continue;
        const bool too_similar = std::any_of(gauntlet.begin(), gauntlet.end(), [&](const BuildTeam& other){ return overlap(team, other) >= 5; });
        if (!too_similar) gauntlet.push_back(std::move(team));
    }
    if (gauntlet.empty()) return std::unexpected(Error{ErrorCode::Format, "could not build a gauntlet from the data"});
    return gauntlet;
}

std::vector<BuildTeam> real_gauntlet(const Dex& dex, const std::vector<BattleEntry>& battles, size_t size, const std::set<std::string>& allowed, int min_games){
    struct Seen{
        BuildTeam team;
        double wins = 0;
        int games = 0;
    };
    std::map<std::string, Seen> seen;
    for (const BattleEntry& battle : battles){
        if (!battle.winner_side()) continue;
        for (const Side side : {Side::P1, Side::P2}){
            if (!battle.has_sheet(side)) continue;
            BuildTeam team;
            for (const Pokemon& p : battle.team(side)){
                Build b{p.name(), to_id(p.item()), to_id(p.ability()), to_id(p.nature()), {}};
                for (const std::string& m : p.moves()) b.moves.push_back(to_id(m));
                if (b.nature.empty()) break;
                team.push_back(std::move(b));
            }
            if (team.size() != 6) continue;
            Seen& entry = seen[team_key(team)];
            if (entry.games == 0) entry.team = std::move(team);
            entry.games++;
            if (battle.won(side)) entry.wins++;
        }
    }

    std::vector<std::pair<double, const Seen*>> ranked;
    for (const auto& [key, entry] : seen){
        if (entry.games >= min_games) ranked.emplace_back(wilson_interval(entry.wins, entry.games).low, &entry);
    }
    std::stable_sort(ranked.begin(), ranked.end(), [](const auto& a, const auto& b){ return a.first > b.first; });

    std::vector<BuildTeam> gauntlet;
    for (const auto& [low, entry] : ranked){
        if (gauntlet.size() >= size) break;
        if (!legal_team(dex, entry->team, allowed.empty() ? nullptr : &allowed)) continue;
        if (std::any_of(gauntlet.begin(), gauntlet.end(), [&](const BuildTeam& other){ return overlap(entry->team, other) >= 5; })) continue;
        gauntlet.push_back(entry->team);
    }
    return gauntlet;
}

Result<EvolveResult> evolve(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config, const ProgressFn& progress){
    const BuildPool pool = BuildPool::create(dex, usage, sets, config.min_used, config.min_sheets, config.allowed_species);
    if (pool.size() < 6) return std::unexpected(Error{ErrorCode::Format, "fewer than six Pokemon have enough data; lower min_used or min_sheets"});
    auto gauntlet = config.gauntlet.empty() ? make_gauntlet(dex, usage, sets, scorer, config) : Result<std::vector<BuildTeam>>(config.gauntlet);
    if (!gauntlet) return std::unexpected(gauntlet.error());
    Evolution evolution(dex, config, std::move(*gauntlet));
    return evolution.run(pool, progress);
}
