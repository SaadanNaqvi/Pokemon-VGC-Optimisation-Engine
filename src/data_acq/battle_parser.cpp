#include "data_acq/battle_parser.hpp"
#include "common/util.hpp"

#include <algorithm>
#include <cctype>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <sstream>

namespace fs = std::filesystem;

namespace {
    std::string normalise(const std::string& s) {
        std::string out;
        for (unsigned char c : s) {
            if (std::isalnum(c)) out += static_cast<char>(std::tolower(c));
        }
        return out;
    }

    std::string field(const std::vector<std::string>& f, size_t i) {
        return i < f.size() ? f[i] : "";
    }

    std::string side_of(const std::string& ident) { 
        return ident.substr(0, 2); 
    }

    std::string nick_of(const std::string& ident){
        const size_t p = ident.find(": ");
        return p == std::string::npos ? ident : ident.substr(p + 2);
    }


    std::string species_of(const std::string& details){
        return details.substr(0, details.find(','));
    }

    // Packed team: NICK|SPECIES|ITEM|ABILITY|MOVES|NATURE|EVS|GENDER|IVS|SHINY|LEVEL|... joined by ']'
    // SPECIES is blank when it equals NICK.
    std::vector<PokemonSet> parse_team(const std::string& packed) {
        std::vector<PokemonSet> team;

        for (const auto& member : split(packed, ']')) {
            const auto f = split(member, '|');
            if (f.size() < 5) continue;

            PokemonSet p;
            p.species = field(f, 1).empty() ? field(f, 0) : field(f, 1);
            p.item = field(f, 2);
            p.ability = field(f, 3);
            p.moves = split(field(f, 4), ',');
            p.nature = field(f, 5);
            p.gender = field(f, 7);
            team.push_back(p);
        }

        return team;
    }

    int parse_game_number(const std::string& line){
        const size_t p = line.find("Game ");
        return p == std::string::npos ? 0 : std::atoi(line.c_str() + p + 5);
    }

}

bool parse_battle(const std::string& raw_replay_json, BattleEntry& out){
    const ojson data = ojson::parse(raw_replay_json, nullptr, false);
    if (data.is_discarded() || !data.contains("log") || !data["log"].is_string()) return false;

    out = BattleEntry{};
    out.id     = data.value("id", "");
    out.format = data.value("format", "");

    std::map<std::string, size_t> slot;
    std::map<std::string, std::string> display;

    auto team_of = [&](const std::string& side) -> std::vector<PokemonSet>& {
        return side == "p1" ? out.team1 : out.team2;
    };

    auto resolve = [&](const std::string& ident) -> std::string {
        if (ident.size() < 4) return "";
        const auto it = display.find(side_of(ident) + nick_of(ident));
        return it != display.end() ? it->second : nick_of(ident);
    };

    int turn = 0;
    std::vector<PokemonSet> preview1, preview2; // species-only, from |poke| lines

    for (const auto& line : split(data["log"].get<std::string>(), '\n')) {
        if (line.size() < 2 || line[0] != '|') continue;

        const auto parts = split(line, '|'); 
        const std::string type = field(parts, 1);

        if(type == "uhtml" && field(parts, 2) == "bestof") {
            out.game_number = parse_game_number(line);

        } 
        else if (type == "player") {
            const std::string side = field(parts, 2);
            const std::string name = field(parts, 3);
            if (name.empty()) continue; // Showdown re-sends a blank |player| when someone leaves
            const std::string r    = field(parts, 5);
            const int rating = r.empty() ? 0 : std::atoi(r.c_str());
            if (side == "p1") { out.player1 = name; out.rating1 = rating; }
            if (side == "p2") { out.player2 = name; out.rating2 = rating; }

        } 
        else if (type == "poke") {
            PokemonSet p;
            p.species = species_of(field(parts, 3));
            (field(parts, 2) == "p1" ? preview1 : preview2).push_back(p);

        }
        else if (type == "showteam") {
            const size_t start = std::string("|showteam|p1|").size();
            if (line.size() > start) {
                const std::string side = line.substr(10, 2);
                team_of(side) = parse_team(line.substr(start));
                (side == "p1" ? out.sheet1 : out.sheet2) = true;
            }

        } 
        else if (type == "turn") {
            turn = std::atoi(field(parts, 2).c_str());
            out.turns = std::max(out.turns, turn);

        }
        else if (type == "switch" || type == "drag") {
            const std::string ident = field(parts, 2);
            if (ident.size() < 4) continue;

            // No open team sheet shared: fall back to the species-only team preview.
            if (out.team1.empty()) out.team1 = preview1;
            if (out.team2.empty()) out.team2 = preview2;

            const std::string side = side_of(ident);
            const std::string key  = side + nick_of(ident);
            const std::string species = species_of(field(parts, 3));
            auto& team = team_of(side);

            if (!slot.count(key)) {
                const std::string want = normalise(species);
                const std::string base = normalise(species.substr(0, species.find('-')));
                for (int pass = 0; pass < 2 && !slot.count(key); pass++) {
                    for (size_t i = 0; i < team.size(); i++) {
                        if (team[i].brought) continue;
                        const std::string have = normalise(team[i].species);
                        if (pass == 0 ? have == want : normalise(team[i].species.substr(0, team[i].species.find('-'))) == base) {
                            slot[key] = i;
                            team[i].brought = true;
                            team[i].lead = (turn == 0);
                            break;
                        }
                    }
                }
            }

            display[key] = slot.count(key) ? team[slot[key]].species : species;

            BattleEvent e;
            e.turn = turn; e.player = side; e.pokemon = display[key]; e.event = "switch";
            out.events.push_back(e);

        } 
        else if (type == "move") {
            bool secondary = false;
            for (size_t i = 5; i < parts.size(); i++) secondary |= parts[i].rfind("[from]", 0) == 0;
            if (secondary || field(parts, 2).size() < 4) continue;

            BattleEvent e;
            e.turn = turn;
            e.player = side_of(field(parts, 2));
            e.pokemon = resolve(field(parts, 2));
            e.event = "move";
            e.move = field(parts, 3);
            e.target = resolve(field(parts, 4));
            out.events.push_back(e);

        } 
        else if (type == "faint" || type == "-mega") {
            const std::string ident = field(parts, 2);
            if (ident.size() < 4) continue;

            BattleEvent e;
            e.turn = turn;
            e.player = side_of(ident);
            e.pokemon = resolve(ident);
            e.event = (type == "faint") ? "faint" : "mega";
            out.events.push_back(e);

        } 
        else if (type == "win") out.winner = field(parts, 2);
    }

    return !out.team1.empty() && !out.team2.empty();
}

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

int run_battle_parser(){
    const fs::path dir = "data/replays";
    if (!fs::is_directory(dir)) {
        std::cerr << "No " << dir << " folder. Run the showdown scraper first.\n";
        return 1;
    }

    std::vector<fs::path> files;
    for (const auto& entry : fs::directory_iterator(dir)){
        if (entry.path().extension() == ".json") files.push_back(entry.path());
    }
    std::sort(files.begin(), files.end());

    std::vector<BattleEntry> battles;
    int failed = 0;

    for (const auto& path : files) {
        std::ifstream in(path);
        std::stringstream buf;
        buf << in.rdbuf();

        BattleEntry b;
        if (!parse_battle(buf.str(), b)){
            std::cerr << "Could not parse " << path.filename() << '\n';
            failed++;
            continue;
        }
        battles.push_back(std::move(b));
    }

    std::ofstream out("data/battles.json");
    if (!out) {
        std::cerr << "Could not open data/battles.json\n";
        return 1;
    }

    out << "[\n";
    for (size_t i = 0; i < battles.size(); i++) {
        out << battle_to_text(battles[i]) << (i + 1 < battles.size() ? ",\n" : "\n");
    }
    out << "]\n";

    std::cout << "Parsed " << battles.size() << " battles (" << failed << " failed) -> data/battles.json\n";
    return 0;
}
