#include <iostream>
#include <string>

#include "data_acq/regulation_scraper.hpp"
#include "data_acq/showdown_scraper.hpp"

int main(int argc, char* argv[]) {
    const std::string cmd = argc > 1 ? argv[1] : "all";

    if (cmd == "regulation") return run_regulation_scraper();
    if (cmd == "showdown")   return run_showdown_scraper();
    if (cmd == "all") {
        int rc = run_regulation_scraper();
        if (rc != 0) return rc;
        return run_showdown_scraper();
    }

    std::cerr << "Usage: data_acq [regulation|showdown|all]\n";
    return 1;
}
