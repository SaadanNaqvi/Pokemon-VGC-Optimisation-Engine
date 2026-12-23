#pragma once

#include <string>
#include <vector>

#include "common/types.hpp"
#include "common/error_handler.hpp"

[[nodiscard]]
Result<std::vector<BattleEntry>> load_battles(const std::string& path = "data/battles.json");
