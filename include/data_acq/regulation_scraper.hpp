#pragma once

#include "common/error_handler.hpp"

// Builds the legal roster from Showdown's own Pokemon Champions data
[[nodiscard]]
Result<void> run_regulation_scraper();
