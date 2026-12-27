#pragma once

#include "common/error_handler.hpp"

struct ScrapeOptions{
    int threads = 6;
    size_t limit = 0;   // most replays to download this run, newest first; 0 = all of them
    int min_rating = 0; // skip replays rated below this (replays with no rating are kept only when 0)
};

// Pages through Showdown's replay search for every Reg M-D format, then downloads what is missing.
// max_pages_per_format: 0 = keep going until the search runs out.
[[nodiscard]]
Result<void> run_showdown_scraper(int max_pages_per_format = 0, const ScrapeOptions& options = {});
