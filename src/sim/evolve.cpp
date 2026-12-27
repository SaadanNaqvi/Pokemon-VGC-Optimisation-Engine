#include "sim/evolve.hpp"

#include <algorithm>
#include <chrono>
#include <random>
#include <set>

#include "analysis/search.hpp"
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

    class Evolution{
        public:
            Evolution(const Dex& dex, const EvolveConfig& config, std::vector<BuildTeam> gauntlet) : dex_(dex), config_(config), gauntlet_(std::move(gauntlet)), rng_(static_cast<std::uint64_t>(config.seed)){
                for (const BuildTeam& team : gauntlet_) packed_gauntlet_.push_back(pack_team(dex, team).value_or(""));
                options_.showdown_dir = config.showdown_dir;
                options_.format_id = config.format_id;
                options_.threads = config.threads;
            }

            [[nodiscard]]
            Result<EvolveResult> run(const BuildPool& pool, const ProgressFn& progress){
                const auto started = std::chrono::steady_clock::now();
                std::vector<size_t> population;

                int guard = 0;
                while (population.size() < config_.population && guard++ < static_cast<int>(config_.population) * 20){
                    auto team = pool.random_team(rng_, config_.random_fraction);
                    if (team) add(std::move(*team), 0, population);
                }
                if (population.empty()) return std::unexpected(Error{ErrorCode::Format, "could not build any legal random team"});

                if (auto r = evaluate(population, config_.games_per_opponent); !r) return std::unexpected(r.error());
                report(0, population, started, progress);

                for (int generation = 1; generation <= config_.generations; generation++){
                    sort_by_fitness(population);
                    const size_t refresh = std::max<size_t>(1, config_.population / 4);
                    const std::vector<size_t> leaders(population.begin(), population.begin() + static_cast<std::ptrdiff_t>(std::min(refresh, population.size())));
                    if (auto r = evaluate(leaders, config_.games_per_opponent); !r) return std::unexpected(r.error());

                    std::vector<size_t> children;
                    const size_t wanted = std::max<size_t>(1, config_.population / 2);
                    int tries = 0;
                    while (children.size() < wanted && tries++ < static_cast<int>(wanted) * 30){
                        auto child = breed(pool, population);
                        if (child) add(std::move(*child), generation, children);
                    }
                    if (auto r = evaluate(children, config_.games_per_opponent); !r) return std::unexpected(r.error());

                    for (size_t c : children) population.push_back(c);
                    population.erase(std::remove_if(population.begin(), population.end(), [&](size_t i){ return all_[i].failed; }), population.end());
                    sort_by_fitness(population);
                    if (population.size() > config_.population) population.resize(config_.population);
                    report(generation, population, started, progress);
                }

                sort_by_fitness(population);
                const size_t finalists = std::min(population.size(), std::max<size_t>(config_.results * 2, config_.results));
                population.resize(finalists);
                if (auto r = evaluate(population, config_.final_games); !r) return std::unexpected(r.error());
                std::sort(population.begin(), population.end(), [&](size_t a, size_t b){
                    return all_[a].win_interval().low > all_[b].win_interval().low;
                });

                EvolveResult result;
                result.gauntlet = gauntlet_;
                result.total_games = total_games_;
                for (size_t i = 0; i < std::min(config_.results, population.size()); i++) result.best.push_back(all_[population[i]]);
                result.history = std::move(all_);
                return result;
            }

        private:
            [[nodiscard]]
            double fitness(const Individual& ind) const{
                const double prior = static_cast<double>(gauntlet_.size()) * config_.games_per_opponent;
                return (ind.wins + 0.5 * prior) / (ind.games + prior);
            }

            void sort_by_fitness(std::vector<size_t>& indices) const{
                std::stable_sort(indices.begin(), indices.end(), [&](size_t a, size_t b){ return fitness(all_[a]) > fitness(all_[b]); });
            }

            void add(BuildTeam team, int born, std::vector<size_t>& into){
                if (!seen_.insert(team_key(team)).second) return;
                Individual ind;
                ind.team = std::move(team);
                ind.born = born;
                all_.push_back(std::move(ind));
                into.push_back(all_.size() - 1);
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
                const size_t half = std::max<size_t>(2, sorted.size() / 2);
                const size_t limit = std::min(half, sorted.size());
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
            Result<void> evaluate(const std::vector<size_t>& who, int games){
                std::vector<std::string> packed;
                for (size_t i : who){
                    const auto p = pack_team(dex_, all_[i].team);
                    if (!p) return std::unexpected(p.error());
                    packed.push_back(*p);
                }

                std::vector<MatchSpec> specs;
                for (size_t w = 0; w < who.size(); w++){
                    for (size_t g = 0; g < gauntlet_.size(); g++){
                        MatchSpec spec;
                        spec.a = Seat{&all_[who[w]].team, &packed[w], PlayerKind::Smart, {}};
                        spec.b = Seat{&gauntlet_[g], &packed_gauntlet_[g], PlayerKind::Smart, {}};
                        spec.games = games;
                        spec.seed = static_cast<int>(rng_() % 1000000);
                        specs.push_back(std::move(spec));
                    }
                }

                const std::vector<MatchResult> results = play_matches(dex_, specs, options_);
                for (size_t k = 0; k < results.size(); k++){
                    Individual& ind = all_[who[k / gauntlet_.size()]];
                    if (results[k].error){
                        ind.failed = true;
                        continue;
                    }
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
                double sum = 0;
                const Individual* best = nullptr;
                for (size_t i : population){
                    sum += all_[i].win_rate();
                    if (!best || fitness(all_[i]) > fitness(*best)) best = &all_[i];
                }
                if (best){
                    r.best_rate = best->win_rate();
                    r.best_games = best->games;
                }
                r.mean_rate = population.empty() ? 0.0 : sum / static_cast<double>(population.size());
                r.seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - started).count();
                progress(r);
            }

            const Dex& dex_;
            EvolveConfig config_;
            std::vector<BuildTeam> gauntlet_;
            std::vector<std::string> packed_gauntlet_;
            MatchOptions options_;
            std::mt19937_64 rng_;
            std::vector<Individual> all_;
            std::set<std::string> seen_;
            int total_games_ = 0;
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
        if (team.size() != chosen.size() || !legal_team(dex, team)) continue;
        const bool too_similar = std::any_of(gauntlet.begin(), gauntlet.end(), [&](const BuildTeam& other){ return overlap(team, other) >= 5; });
        if (!too_similar) gauntlet.push_back(std::move(team));
    }
    if (gauntlet.empty()) return std::unexpected(Error{ErrorCode::Format, "could not build a gauntlet from the data"});
    return gauntlet;
}

Result<EvolveResult> evolve(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config, const ProgressFn& progress){
    const BuildPool pool = BuildPool::create(dex, usage, sets, config.min_used, config.min_sheets);
    if (pool.size() < 6) return std::unexpected(Error{ErrorCode::Format, "fewer than six Pokemon have enough data; lower min_used or min_sheets"});
    auto gauntlet = make_gauntlet(dex, usage, sets, scorer, config);
    if (!gauntlet) return std::unexpected(gauntlet.error());
    Evolution evolution(dex, config, std::move(*gauntlet));
    return evolution.run(pool, progress);
}
