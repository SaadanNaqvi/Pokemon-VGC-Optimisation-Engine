#include <fstream>

#include "common/battle_loader.hpp"
#include "common/util.hpp"

namespace{
    template <typename T>
    T get_or(const ojson& j, const char* key, T fallback){
        const auto it = j.find(key);
        if (it == j.end() || it->is_null()) return fallback;
        return it->get<T>();
    }

    PokemonSet set_from_json(const ojson& j){
        PokemonSet p;
        p.species = get_or<std::string>(j, "species", "");
        p.item = get_or<std::string>(j, "item", "");
        p.ability = get_or<std::string>(j, "ability", "");
        p.moves = get_or<std::vector<std::string>>(j, "moves", {});
        p.nature = get_or<std::string>(j, "nature", "");
        p.gender = get_or<std::string>(j, "gender", "");
        p.brought = get_or<bool>(j, "brought", false);
        p.lead = get_or<bool>(j, "lead", false);
        return p;
    }

    std::vector<PokemonSet> team_from_json(const ojson& j){
        std::vector<PokemonSet> team;
        if (!j.is_array()) return team;
        for (const auto& p : j) team.push_back(set_from_json(p));
        return team;
    }

    BattleEvent event_from_json(const ojson& j) {
        BattleEvent e;
        e.turn = get_or<int>(j, "turn", 0);
        e.player = get_or<std::string>(j, "player", "");
        e.pokemon = get_or<std::string>(j, "pokemon", "");
        e.event = get_or<std::string>(j, "event", "");
        e.move = get_or<std::string>(j, "move", "");
        e.target = get_or<std::string>(j, "target", "");
        return e;
    }

    BattleEntry battle_from_json(const ojson& j){
        BattleEntry b;
        b.id = get_or<std::string>(j, "id", "");
        b.format = get_or<std::string>(j, "format", "");
        b.game_number = get_or<int>(j, "game", 0);
        b.turns = get_or<int>(j, "turns", 0);
        b.winner = get_or<std::string>(j, "winner", "");

        if (j.contains("players") && j["players"].is_object()){
            const auto& p = j["players"];
            if (p.contains("p1")){
                b.player1 = get_or<std::string>(p["p1"], "name", "");
                b.rating1 = get_or<int>(p["p1"], "rating", 0);
            }
            if (p.contains("p2")){
                b.player2 = get_or<std::string>(p["p2"], "name", "");
                b.rating2 = get_or<int>(p["p2"], "rating", 0);
            }
        }

        if (j.contains("team_sheets") && j["team_sheets"].is_object()){
            b.sheet1 = get_or<bool>(j["team_sheets"], "p1", false);
            b.sheet2 = get_or<bool>(j["team_sheets"], "p2", false);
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
