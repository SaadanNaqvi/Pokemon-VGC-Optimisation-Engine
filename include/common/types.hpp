#pragma once

#include <optional>
#include <string>
#include <string_view>
#include <vector>

#include "common/pokemon.hpp"

struct ReplayEntry {
    std::string id;
    std::string format;
    std::vector<std::string> players;
    int rating = 0; // 0 = unrated / unknown
    long long upload_time = 0; // unix seconds
};

struct BattleEvent {
    int turn = 0;          
    std::string player;    
    std::string pokemon;   
    std::string event;    
    std::string move;
    std::string target;
};

enum class Side{ P1, P2 };

[[nodiscard]]
constexpr Side opponent(Side s){ return s == Side::P1 ? Side::P2 : Side::P1; }

[[nodiscard]]
constexpr std::string_view side_name(Side s){ return s == Side::P1 ? "p1" : "p2"; }

[[nodiscard]]
constexpr std::optional<Side> side_from(std::string_view name){
    if (name == "p1") return Side::P1;
    if (name == "p2") return Side::P2;
    return std::nullopt;
}

struct BattleEntry {
    std::string id;
    std::string format;
    int game_number = 0;   
    std::string series_id; // the Bo3 series this game belongs to; empty outside Bo3
    int turns = 0;

    std::string player1;
    std::string player2;
    int rating1 = 0;       
    int rating2 = 0;
    std::string winner;    

    // Teams always list the 6 species from team preview. Items/abilities/moves are only
    // filled in when that player shared an open team sheet (always in Bo3, optional otherwise).
    Team team1;
    Team team2;
    bool sheet1 = false;
    bool sheet2 = false;

    std::vector<BattleEvent> events;

    [[nodiscard]]
    const Team& team(Side s) const { return s == Side::P1 ? team1 : team2; }

    [[nodiscard]]
    const std::string& player(Side s) const { return s == Side::P1 ? player1 : player2; }

    [[nodiscard]]
    int rating(Side s) const { return s == Side::P1 ? rating1 : rating2; }

    [[nodiscard]]
    bool has_sheet(Side s) const { return s == Side::P1 ? sheet1 : sheet2; }

    // nullopt when nobody won (tie, aborted game) or the winner matches neither player
    [[nodiscard]]
    std::optional<Side> winner_side() const{
        if (winner.empty()) return std::nullopt;
        if (winner == player1) return Side::P1;
        if (winner == player2) return Side::P2;
        return std::nullopt;
    }

    [[nodiscard]]
    bool won(Side s) const { return winner_side() == s; }

    // Games that are not independent share a cluster: a Bo3 series, otherwise the game itself.
    [[nodiscard]]
    std::string cluster_id() const{ return series_id.empty() ? id : series_id; }

    // One player's side of a cluster. A player keeps their team across a series even when sides swap.
    [[nodiscard]]
    std::string cluster_id(Side s) const{
        return series_id.empty() ? id + ":" + std::string(side_name(s)) : series_id + ":" + player(s);
    }

    // true if `mon` (a member of team(s)) mega evolved at any point in this battle
    [[nodiscard]]
    bool mega_evolved(Side s, const Pokemon& mon) const{
        for (const auto& e : events){
            if (e.event == "mega" && e.player == side_name(s) && e.pokemon == mon.name()) return true;
        }
        return false;
    }
};
