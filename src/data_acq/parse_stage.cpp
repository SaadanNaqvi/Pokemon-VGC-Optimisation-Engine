#include <algorithm>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <sstream>
#include <system_error>

#include "data_acq/parse_stage.hpp"
#include "common/battle_parser.hpp"
#include "common/util.hpp"

namespace fs = std::filesystem;

namespace{
    ojson set_to_json(const PokemonSet& p){
        return{
            {"species", p.species},
            {"item", p.item},
            {"ability", p.ability},
            {"moves", p.moves},
            {"nature", p.nature},
            {"gender", p.gender},
            {"brought", p.brought},
            {"lead", p.lead}
        };
    }

    ojson team_to_json(const std::vector<PokemonSet>& team){
        ojson arr = ojson::array();
        for (const auto& p : team) arr.push_back(set_to_json(p));
        return arr;
    }

    ojson event_to_json(const BattleEvent& e){
        ojson j = {{"turn", e.turn}, {"player", e.player}, {"pokemon", e.pokemon}, {"event", e.event}};
        if (!e.move.empty())   j["move"] = e.move;
        if (!e.target.empty()) j["target"] = e.target;
        return j;
    }

    std::string battle_to_text(const BattleEntry& b) {
        auto rating = [](int r) { return r > 0 ? ojson(r) : ojson(nullptr); };
        const char* side = b.winner.empty() ? nullptr : (b.winner == b.player1 ? "p1" : (b.winner == b.player2 ? "p2" : nullptr));

        ojson events = ojson::array();
        for (const auto& e : b.events) events.push_back(event_to_json(e));

        std::ostringstream o;
        o << "  {\n";
        o << "    \"id\": " << ojson(b.id).dump() << ",\n";
        o << "    \"format\": " << ojson(b.format).dump() << ",\n";
        o << "    \"game\": " << b.game_number << ",\n";
        o << "    \"turns\": " << b.turns << ",\n";
        o << "    \"winner\": " << ojson(b.winner).dump() << ",\n";
        o << "    \"winner_side\": " << (side ? ojson(side) : ojson(nullptr)).dump() << ",\n";
        o << "    \"players\": " << ojson{{"p1", {{"name", b.player1}, {"rating", rating(b.rating1)}}},
                                        {"p2", {{"name", b.player2}, {"rating", rating(b.rating2)}}}}.dump() << ",\n";
        o << "    \"team_sheets\": " << ojson{{"p1", b.sheet1}, {"p2", b.sheet2}}.dump() << ",\n";
    o << "    \"teams\": {\n";
        o << "      \"p1\": [\n" << dump_lines(team_to_json(b.team1), 8) << "      ],\n";
        o << "      \"p2\": [\n" << dump_lines(team_to_json(b.team2), 8) << "      ]\n";
        o << "    },\n";
        o << "    \"events\": [\n" << dump_lines(events, 6) << "    ]\n";
        o << "  }";
        return o.str();
    }

} 

Result<void> run_battle_parser(){
    const fs::path dir = "data/replays";
    std::error_code ec;
    if (!fs::is_directory(dir, ec)) {
        return std::unexpected(Error{ErrorCode::Io, dir.string() + " is not a folder. Run the showdown scraper first."});
    }

    std::vector<fs::path> files;
    fs::directory_iterator it(dir, ec);
    for (const fs::directory_iterator end; !ec && it != end; it.increment(ec)) {
        if (it->path().extension() == ".json") files.push_back(it->path());
    }
    if (ec) return std::unexpected(Error{ErrorCode::Io, "cannot list " + dir.string() + ": " + ec.message()});
    std::sort(files.begin(), files.end());

    std::vector<BattleEntry> battles;
    int failed = 0;

    for (const auto& path : files) {
        std::ifstream in(path);
        if (!in) {
            std::cerr << path.filename() << ": cannot open\n";
            failed++;
            continue;
        }
        std::stringstream buf;
        buf << in.rdbuf();

        auto b = parse_battle(buf.str());
        if (!b) {
            std::cerr << path.filename() << ": " << b.error().message << '\n';
            failed++;
            continue;
        }
        battles.push_back(std::move(*b));
    }

    // All-or-nothing: if every replay failed, don't clobber a good battles.json with "[]".
    if (battles.empty() && !files.empty()) {
        return std::unexpected(Error{ErrorCode::Format, "none of the " + std::to_string(files.size()) + " replays could be parsed"});
    }

    const std::string out_path = "data/battles.json";
    std::ofstream out(out_path);
    if (!out) return std::unexpected(Error{ErrorCode::Io, "cannot open " + out_path});

    out << "[\n";
    for (size_t i = 0; i < battles.size(); i++) {
        out << battle_to_text(battles[i]) << (i + 1 < battles.size() ? ",\n" : "\n");
    }
    out << "]\n";
    out.flush();
    if (!out) return std::unexpected(Error{ErrorCode::Io, "write failed: " + out_path});

    std::cout << "Parsed " << battles.size() << " battles (" << failed << " failed) -> " << out_path << '\n';
    return {};
}
