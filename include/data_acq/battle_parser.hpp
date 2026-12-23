#pragma once

#include <string_view>

#include "common/types.hpp"
#include "common/error_handler.hpp"

// Parse one raw Showdown replay (the .json file contents) into a BattleEntry.
// Errors: Parse = not JSON, Format = missing log / no teams.
[[nodiscard]]
Result<BattleEntry> parse_battle(std::string_view raw_replay_json);

// data/replays/*.json -> data/battles.json
[[nodiscard]]
Result<void> run_battle_parser();
