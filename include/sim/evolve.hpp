#pragma once

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

#include "analysis/scorer.hpp"
#include "analysis/sets.hpp"
#include "analysis/usage.hpp"
#include "analysis/wilson.hpp"
#include "common/error_handler.hpp"
#include "common/types.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

struct EvolveConfig{
    size_t population = 24;
    int generations = 8;
    size_t gauntlet_size = 6;
    size_t hall_size = 6;
    int games_per_opponent = 4;
    int final_games = 30;
    size_t results = 5;
    int min_used = 100;
    int min_sheets = 5;
    int min_build_games = 30;
    double random_fraction = 0.25;
    int seed = 1;
    unsigned threads = 0;
    int best_of = 3; // a "game" above is a Bo3 series when this is 3
    bool validate = true;
    std::set<std::string> allowed_species;
    std::vector<BuildTeam> gauntlet; // first opponents; empty means make_gauntlet
    std::string showdown_dir;
    std::string format_id = "gen9championsvgc2026regmd";
};

struct Record{
    double wins = 0;
    int games = 0;
};

// A team and its results. Ties count a half. `record` is per opponent, keyed by the index into
// EvolveResult::opponents; wins and games add it all up.
struct Individual{
    BuildTeam team;
    std::map<int, Record> record;
    double wins = 0;
    int games = 0;
    int born = 0;
    bool failed = false;

    [[nodiscard]]
    double win_rate() const{ return games == 0 ? 0.0 : wins / games; }

    [[nodiscard]]
    Interval win_interval() const{ return wilson_interval(wins, games); }
};

struct GenerationReport{
    int generation = 0;
    size_t evaluated = 0;
    int total_games = 0;
    double best_rate = 0;
    int best_games = 0;
    double mean_rate = 0;
    double seconds = 0;
    size_t seeds = 0;
    size_t champions = 0;
    size_t rejected = 0;
};

struct EvolveResult{
    std::vector<BuildTeam> opponents; // every opponent ever used: the seeds first, then champions as they were added
    std::vector<int> gauntlet;        // indices into opponents of the final gauntlet
    std::vector<Individual> best;     // wins and games here are against the final gauntlet only
    std::vector<Individual> history;  // every team tried, with its full record
    int total_games = 0;
    size_t rejected = 0;              // teams the format validator refused
};

using ProgressFn = std::function<void(const GenerationReport&)>;

// The first opponents: a team grown by the beam search around each of the most used Pokemon, each
// with its best builds. Teams sharing five or more Pokemon with one already chosen are skipped.
[[nodiscard]]
Result<std::vector<BuildTeam>> make_gauntlet(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config);

// Opponents people really played: teams from shared team sheets with at least min_games decided
// games, best win interval lower bound first, at most size of them, none sharing five or more
// Pokemon with an earlier one.
[[nodiscard]]
std::vector<BuildTeam> real_gauntlet(const Dex& dex, const std::vector<BattleEntry>& battles, size_t size, const std::set<std::string>& allowed, int min_games = 10);

[[nodiscard]]
Result<EvolveResult> evolve(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config, const ProgressFn& progress = {});
