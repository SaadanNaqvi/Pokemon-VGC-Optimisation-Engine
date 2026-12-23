#pragma once

#include "common/error_handler.hpp"

// Pages through Showdown's replay search for every Reg M-D format, then downloads
// max_pages_per_format: 0 = keep going until the search runs out.
[[nodiscard]]
Result<void> run_showdown_scraper(int max_pages_per_format = 0);
