#include "sim/protocol.hpp"

#include "sim/mon.hpp"

namespace{
    // "157/157", "0 fnt", or "88/157 brn"
    void parse_condition(const std::string& condition, SidePokemon& p){
        const size_t space = condition.find(' ');
        const std::string hp = condition.substr(0, space);
        const std::string status = space == std::string::npos ? "" : condition.substr(space + 1);
        p.fainted = status == "fnt";
        p.status = p.fainted ? "" : status;

        const size_t slash = hp.find('/');
        if (slash == std::string::npos){
            p.hp = p.fainted ? 0 : 1;
            return;
        }
        p.hp = std::stoi(hp.substr(0, slash));
        p.max_hp = std::max(1, std::stoi(hp.substr(slash + 1)));
    }

    SidePokemon parse_pokemon(const ojson& j){
        SidePokemon p;
        const std::string ident = json_or<std::string>(j, "ident", "");
        const size_t colon = ident.find(": ");
        p.nickname = colon == std::string::npos ? ident : ident.substr(colon + 2);
        const std::string details = json_or<std::string>(j, "details", "");
        p.species = details.substr(0, details.find(','));
        parse_condition(json_or<std::string>(j, "condition", "0 fnt"), p);
        p.active = json_or<bool>(j, "active", false);
        p.commanding = json_or<bool>(j, "commanding", false);
        p.moves = json_or<std::vector<std::string>>(j, "moves", {});
        p.item = json_or<std::string>(j, "item", "");
        p.ability = json_or<std::string>(j, "ability", "");
        if (j.contains("stats")){
            for (const auto& [key, value] : j["stats"].items()){
                const int i = stat_index(key);
                if (i >= 0) p.stats[static_cast<size_t>(i)] = value.get<int>();
            }
        }
        return p;
    }

    ActiveSlot parse_active(const ojson& j){
        ActiveSlot a;
        a.trapped = json_or<bool>(j, "trapped", false) || json_or<bool>(j, "maybeTrapped", false);
        a.can_mega = json_or<bool>(j, "canMegaEvo", false);
        if (j.contains("moves")){
            for (const auto& m : j["moves"]){
                MoveOption option;
                option.id = json_or<std::string>(m, "id", "");
                option.target = json_or<std::string>(m, "target", "");
                option.disabled = json_or<bool>(m, "disabled", false);
                a.moves.push_back(std::move(option));
            }
        }
        return a;
    }

    std::string packed_set(const Dex& dex, const Build& build, const Stats& spread){
        const SpeciesData* species = dex.species(build.species);
        std::string moves;
        for (const std::string& m : build.moves){
            if (!moves.empty()) moves += ",";
            moves += m;
        }
        std::string evs;
        for (size_t i = 0; i < spread.size(); i++){
            if (i > 0) evs += ",";
            evs += std::to_string(spread[i]);
        }
        const std::string nature = dex.nature(build.nature) ? dex.nature(build.nature)->id : build.nature;
        return species->name + "||" + build.item + "|" + build.ability + "|" + moves + "|" + nature + "|" + evs + "||||50|";
    }
}

Result<Request> parse_request(const ojson& json){
    Request r;
    try{
        r.wait = json_or<bool>(json, "wait", false);
        r.team_preview = json_or<bool>(json, "teamPreview", false);
        if (json.contains("forceSwitch")) r.force_switch = json["forceSwitch"].get<std::vector<bool>>();
        if (json.contains("active")){
            for (const auto& a : json["active"]){
                if (a.is_object()) r.active.push_back(parse_active(a));
                else r.active.push_back(std::nullopt);
            }
        }
        if (json.contains("side")){
            r.side_id = json_or<std::string>(json["side"], "id", "");
            for (const auto& p : json["side"]["pokemon"]) r.pokemon.push_back(parse_pokemon(p));
        }
    }
    catch (const std::exception& e){
        return std::unexpected(Error{ErrorCode::Parse, std::string("bad request from the engine: ") + e.what()});
    }
    return r;
}

Result<std::string> pack_team(const Dex& dex, const BuildTeam& team){
    std::string packed;
    for (const Build& build : team){
        const auto spread = optimal_spread(dex, build);
        if (!spread) return std::unexpected(spread.error());
        if (!packed.empty()) packed += "]";
        packed += packed_set(dex, build, *spread);
    }
    return packed;
}
