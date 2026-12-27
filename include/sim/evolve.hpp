#pragma once

#include <functional>
#include <string>
#include <vector>

#include "analysis/scorer.hpp"
#include "analysis/sets.hpp"
#include "analysis/usage.hpp"
#include "analysis/wilson.hpp"
#include "common/error_handler.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

struct EvolveConfig{
    size_t population = 24;
    int generations = 8;
    size_t gauntlet_size = 6;
    int games_per_opponent = 4;
    int final_games = 30;
    size_t results = 5;
    int min_used = 100;
    int min_sheets = 5;
    int min_build_games = 30;
    double random_fraction = 0.25;
    int seed = 1;
    unsigned threads = 0;
    std::string showdown_dir;
    std::string format_id = "gen9championsvgc2026regmd";
};

// A team and its record against the gauntlet. Ties count a half.
struct Individual{
    BuildTeam team;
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
};

struct EvolveResult{
    std::vector<BuildTeam> gauntlet;
    std::vector<Individual> best;
    std::vector<Individual> history;
    int total_games = 0;
};

using ProgressFn = std::function<void(const GenerationReport&)>;

// The opponents: a team grown by the beam search around each of the most used Pokemon, each with
// its best builds. Teams sharing five or more Pokemon with one already chosen are skipped.
[[nodiscard]]
Result<std::vector<BuildTeam>> make_gauntlet(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config);

// Evolves teams against the gauntlet. Start from random legal teams; each generation re-tests the
// leaders, breeds children by mutation and crossover from the better half, and keeps the best
// by win rate (shrunk toward 50% while a team has few games). The finalists then play final_games
// per opponent and are ranked by the lower end of their win interval. Games are Smart vs Smart.
[[nodiscard]]
Result<EvolveResult> evolve(const Dex& dex, const UsageTable& usage, const SetTable& sets, const TeamScorer& scorer, const EvolveConfig& config, const ProgressFn& progress = {});
