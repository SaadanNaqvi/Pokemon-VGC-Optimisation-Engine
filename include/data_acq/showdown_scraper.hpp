#pragma once

#include "common/error_handler.hpp"

// Pages through Showdown's replay search for every Reg M-D format, then downloads
// each replay not already on disk.
//   -> data/replays_metadata.json  (merged with whatever was there before)
//   -> data/replays/<id>.json
// max_pages_per_format: 0 = keep going until the search runs out.
[[nodiscard]]
Result<void> run_showdown_scraper(int max_pages_per_format = 0);
