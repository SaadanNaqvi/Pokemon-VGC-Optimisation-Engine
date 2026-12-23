#include <fstream>

#include "common/battle_loader.hpp"
#include "common/pokemon_json.hpp"
#include "common/util.hpp"

namespace{
    Team team_from_json(const ojson& j){
        Team team;
        if (!j.is_array()) return team;
        for (const auto& p : j) team.push_back(p.get<Pokemon>());
        return team;
    }

    BattleEvent event_from_json(const ojson& j) {
        BattleEvent e;
        e.turn = json_or<int>(j, "turn", 0);
        e.player = json_or<std::string>(j, "player", "");
        e.pokemon = json_or<std::string>(j, "pokemon", "");
        e.event = json_or<std::string>(j, "event", "");
        e.move = json_or<std::string>(j, "move", "");
        e.target = json_or<std::string>(j, "target", "");
        return e;
    }

    BattleEntry battle_from_json(const ojson& j){
        BattleEntry b;
        b.id = json_or<std::string>(j, "id", "");
        b.format = json_or<std::string>(j, "format", "");
        b.game_number = json_or<int>(j, "game", 0);
        b.series_id = json_or<std::string>(j, "series", "");
        b.turns = json_or<int>(j, "turns", 0);
        b.winner = json_or<std::string>(j, "winner", "");

        if (j.contains("players") && j["players"].is_object()){
            const auto& p = j["players"];
            if (p.contains("p1")){
                b.player1 = json_or<std::string>(p["p1"], "name", "");
                b.rating1 = json_or<int>(p["p1"], "rating", 0);
            }
            if (p.contains("p2")){
                b.player2 = json_or<std::string>(p["p2"], "name", "");
                b.rating2 = json_or<int>(p["p2"], "rating", 0);
            }
        }

        if (j.contains("team_sheets") && j["team_sheets"].is_object()){
            b.sheet1 = json_or<bool>(j["team_sheets"], "p1", false);
            b.sheet2 = json_or<bool>(j["team_sheets"], "p2", false);
        }

        if (j.contains("teams") && j["teams"].is_object()){
            if (j["teams"].contains("p1")) b.team1 = team_from_json(j["teams"]["p1"]);
            if (j["teams"].contains("p2")) b.team2 = team_from_json(j["teams"]["p2"]);
        }

        if (j.contains("events") && j["events"].is_array()) for (const auto& e : j["events"]) b.events.push_back(event_from_json(e));
        
        return b;
    }

}

Result<std::vector<BattleEntry>> load_battles(const std::string& path) {
    std::ifstream file(path);
    if (!file) return std::unexpected(Error{ErrorCode::Io, "cannot open " + path + " (run `data_acq parse` first)"});

    const ojson data = ojson::parse(file, nullptr, false);
    if (data.is_discarded() || !data.is_array()) {
        return std::unexpected(Error{ErrorCode::Format, path + " is not a JSON array of battles"});
    }

    std::vector<BattleEntry> battles;
    battles.reserve(data.size());
    try {
        // get<T>() throws if a field exists with the wrong type
        for (const auto& b : data) battles.push_back(battle_from_json(b));
    } catch (const ojson::exception& e) {
        return std::unexpected(Error{ErrorCode::Format, path + ": " + e.what()});
    }
    return battles;
}
