#pragma once

#include <string>
#include <vector>

#include "common/error_handler.hpp"
#include "sim/player.hpp"

struct BattleOptions{
    std::string showdown_dir;
    std::string format_id = "gen9championsvgc2026regmd";
    int seed = 1;
    int max_turns = 100;
    bool keep_log = false;
};

struct BattleResult{
    // 0 = the first player won, 1 = the second, -1 = tie or timeout
    int winner = -1;
    int turns = 0;
    bool timed_out = false;
    int invalid_choices = 0;
    std::vector<std::string> log;
};

// Plays one battle in a fresh engine process. Teams are packed (see pack_team).
[[nodiscard]]
Result<BattleResult> run_battle(const std::string& packed_a, const std::string& packed_b, Player& a, Player& b, const BattleOptions& options);
