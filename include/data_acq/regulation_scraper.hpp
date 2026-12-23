#pragma once

#include "common/error_handler.hpp"

// Builds the legal roster from Showdown's own Pokemon Champions data
//   -> data/regulation_mons.json
[[nodiscard]]
Result<void> run_regulation_scraper();
