#include <algorithm>
#include <charconv>
#include <iomanip>
#include <iostream>
#include <string_view>

#include "analysis/usage.hpp"
#include "common/battle_loader.hpp"

namespace{
    constexpr std::string_view kUsage = "Usage: vgc_analysis [usage [top_n]]";

    [[nodiscard]]
    Result<size_t> parse_count(std::string_view text){
        size_t value = 0;
        const auto [end, ec] = std::from_chars(text.data(), text.data() + text.size(), value);
        if (ec != std::errc{} || end != text.data() + text.size()){
            return std::unexpected(Error{ErrorCode::Parse, "top_n must be a non-negative integer, got '" + std::string(text) + "'"});
        }
        return value;
    }

    double percent(int part, size_t whole){
        return whole == 0 ? 0.0 : 100.0 * part / static_cast<double>(whole);
    }

    void print_usage(const UsageTable& usage, size_t sides, size_t top){
        std::vector<std::pair<std::string, UsageStats>> rows(usage.begin(), usage.end());
        std::sort(rows.begin(), rows.end(), [](const auto& a, const auto& b){
            return a.second.in_team != b.second.in_team ? a.second.in_team > b.second.in_team : a.first < b.first;
        });
        if (top > 0 && rows.size() > top) rows.resize(top);

        std::cout << std::left << std::setw(26) << "pokemon" << std::right << std::setw(8) << "team%" << std::setw(8) << "used%" << std::setw(8) << "lead%" << std::setw(8) << "mega%" << std::setw(8) << "win%" << std::setw(8) << "n" << '\n';

        std::cout << std::fixed << std::setprecision(1);
        for (const auto& [name, u] : rows){
            std::cout << std::left << std::setw(26) << name << std::right << std::setw(8) << percent(u.in_team, sides) << std::setw(8) << percent(u.used, sides) << std::setw(8) << percent(u.lead, sides) << std::setw(8) << percent(u.mega_used, static_cast<size_t>(u.used)) << std::setw(8) << 100.0 * u.win_rate() << std::setw(8) << u.used << '\n';
        }
    }

    [[nodiscard]]
    Result<void> run(int argc, char* argv[]){
        const std::string_view cmd = argc > 1 ? argv[1] : "usage";
        if (cmd != "usage") return std::unexpected(Error{ErrorCode::Parse, "unknown command '" + std::string(cmd) + "'. " + std::string(kUsage)});

        size_t top = 20;
        if (argc > 2){
            const auto n = parse_count(argv[2]);
            if (!n) return std::unexpected(n.error());
            top = *n;
        }

        const auto battles = load_battles();
        if (!battles) return std::unexpected(battles.error());

        print_usage(compute_usage(*battles), battles->size() * 2, top);
        return {};
    }
}

int main(int argc, char* argv[]){
    if (const auto r = run(argc, argv); !r){
        std::cerr << "error: " << r.error().message << '\n';
        return 1;
    }
    return 0;
}
