#include <charconv>
#include <iostream>
#include <string_view>

#include "common/error_handler.hpp"
#include "data_acq/battle_parser.hpp"
#include "data_acq/regulation_scraper.hpp"
#include "data_acq/showdown_scraper.hpp"

namespace{
    constexpr std::string_view kUsage = "Usage: data_acq [regulation|showdown [max_pages]|parse|all]";

    [[nodiscard]]
    Result<int> parse_page_limit(std::string_view text) {
        int value = 0;
        const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || end != text.data() + text.size() || value < 0) {
            return std::unexpected(Error{ErrorCode::Parse, "max_pages must be a non-negative integer, got '" + std::string(text) + "'"});
        }
        return value;
    }

    [[nodiscard]]
    Result<void> run(std::string_view cmd, int argc, char* argv[]) {
        if (cmd == "regulation") return run_regulation_scraper();
        if (cmd == "parse") return run_battle_parser();

        if (cmd == "showdown") {
            int max_pages = 0;
            if (argc > 2) {
                const auto limit = parse_page_limit(argv[2]);
                if (!limit) return std::unexpected(limit.error());
                max_pages = *limit;
            }
            return run_showdown_scraper(max_pages);
        }

        if (cmd == "all") {
            if (auto r = run_regulation_scraper(); !r) return r;
            if (auto r = run_showdown_scraper(); !r) return r;
            return run_battle_parser();
        }

        return std::unexpected(Error{ErrorCode::Parse, "unknown command '" + std::string(cmd) + "'. " + std::string(kUsage)});
    }
}

int main(int argc, char* argv[]){
    const std::string_view cmd = argc > 1 ? argv[1] : "all";

    if (const auto r = run(cmd, argc, argv); !r) {
        std::cerr << "error: " << r.error().message << '\n';
        return 1;
    }
    return 0;
}
