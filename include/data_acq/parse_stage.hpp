#pragma once

#include "common/error_handler.hpp"

// The `parse` stage: data/replays/*.json -> data/battles.json
[[nodiscard]]
Result<void> run_battle_parser();
