#pragma once

#include "common/types.hpp"

// Returns false if the replay is malformed.
bool parse_battle(const std::string& raw_replay_json, BattleEntry& out);

int run_battle_parser();
