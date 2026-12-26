#pragma once

#include <string>

#include "sim/dex.hpp"
#include "sim/mon.hpp"

struct CalcContext{
    std::string weather; // "", "sun", "rain", "sand", "snow"
    std::string terrain; // "", "electric", "grassy", "psychic", "misty"
    bool spread = false; // the move is hitting more than one target
};

// Fractions of the defender's max HP before accuracy and multiple hits.
struct Damage{
    double min = 0;
    double max = 0;
    double avg = 0;
    bool immune = false;
};

[[nodiscard]]
Damage calc_damage(const Dex& dex, const Mon& attacker, const Mon& defender, const MoveData& move, const CalcContext& ctx = {});

[[nodiscard]]
double move_hits(const MoveData& move);

[[nodiscard]]
double move_accuracy(const MoveData& move, const Mon& attacker);

// Expected fraction of the defender's HP per use: damage with accuracy and hits.
[[nodiscard]]
double expected_damage(const Dex& dex, const Mon& attacker, const Mon& defender, const MoveData& move, const CalcContext& ctx = {});

struct BestMove{
    const MoveData* move = nullptr;
    double value = 0;
};

[[nodiscard]]
BestMove best_move(const Dex& dex, const Mon& attacker, const Mon& defender, const CalcContext& ctx = {});

[[nodiscard]]
bool is_grounded(const Mon& mon);

// Stat with its boost stage applied.
[[nodiscard]]
int boosted_stat(const Mon& mon, int stat);
