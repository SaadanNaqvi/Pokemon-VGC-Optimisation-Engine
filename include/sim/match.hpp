#pragma once

#include <optional>
#include <string>
#include <vector>

#include "common/error_handler.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

enum class PlayerKind{ Smart, Random };

struct Seat{
    const BuildTeam* team = nullptr;
    const std::string* packed = nullptr;
    PlayerKind kind = PlayerKind::Smart;
    std::string variant; // SmartFeatures text, e.g. "classic" or "noswitch,nodanger"
    std::vector<int> bring;
};

// `games` battles between a and b; a takes the first seat in even games and the second in odd ones.
struct MatchSpec{
    Seat a;
    Seat b;
    int games = 1;
    int seed = 1;
};

struct MatchResult{
    int wins_a = 0;
    int wins_b = 0;
    int ties = 0;
    int timeouts = 0;
    int invalid = 0;
    int turns = 0;
    std::optional<Error> error;

    [[nodiscard]]
    int games() const{ return wins_a + wins_b + ties + timeouts; }

    // A's points: a win is 1, a tie or timeout is a half
    [[nodiscard]]
    double score_a() const{ return wins_a + 0.5 * (ties + timeouts); }
};

struct MatchOptions{
    std::string showdown_dir;
    std::string format_id = "gen9championsvgc2026regmd";
    unsigned threads = 0;
    int best_of = 1; // 3 = every "game" of a spec is a Bo3 series between the same two players
};

// Plays every game of every spec on one thread pool. A spec whose battle fails stops there and
// reports the error; the others carry on.
[[nodiscard]]
std::vector<MatchResult> play_matches(const Dex& dex, const std::vector<MatchSpec>& specs, const MatchOptions& options);
