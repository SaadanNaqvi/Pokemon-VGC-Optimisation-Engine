#include <cstdlib>
#include <iostream>
#include <string>

#include "data_acq/battle_parser.hpp"
#include "data_acq/regulation_scraper.hpp"
#include "data_acq/showdown_scraper.hpp"

int main(int argc, char* argv[]) {
    const std::string cmd = argc > 1 ? argv[1] : "all";

    if (cmd == "regulation") return run_regulation_scraper();
    if (cmd == "showdown") return run_showdown_scraper(argc > 2 ? std::atoi(argv[2]) : 0);
    if (cmd == "parse") return run_battle_parser();
    if (cmd == "all"){
        int rc = run_regulation_scraper();
        if (rc != 0) return rc;
        rc = run_showdown_scraper();
        if (rc != 0) return rc;
        return run_battle_parser();
    }

    std::cerr << "Usage: data_acq [regulation|showdown [max_pages]|parse|all]\n";
    return 1;
}
