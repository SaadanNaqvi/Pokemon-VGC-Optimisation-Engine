#pragma once

#include <string_view>

#include "common/error_handler.hpp"
#include "common/types.hpp"

// Raw Showdown protocol text ("|player|p1|...\n|turn|1\n...") -> BattleEntry.
[[nodiscard]]
Result<BattleEntry> parse_battle_log(std::string_view log, std::string_view id = {}, std::string_view format = {});

// A downloaded replay file (the JSON from replay.pokemonshowdown.com/<id>.json).
[[nodiscard]]
Result<BattleEntry> parse_battle(std::string_view raw_replay_json);
