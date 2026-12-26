#pragma once

#include <array>
#include <optional>
#include <string>
#include <vector>

#include "common/error_handler.hpp"
#include "common/util.hpp"
#include "sim/build.hpp"
#include "sim/dex.hpp"

struct MoveOption{
    std::string id;
    std::string target;
    bool disabled = false;
};

struct ActiveSlot{
    std::vector<MoveOption> moves;
    bool trapped = false;
    bool can_mega = false;
};

struct SidePokemon{
    std::string nickname;
    std::string species;
    int hp = 0;
    int max_hp = 1;
    bool fainted = false;
    std::string status;
    bool active = false;
    bool commanding = false;
    Stats stats{};
    std::vector<std::string> moves;
    std::string item;
    std::string ability;

    [[nodiscard]]
    double hp_fraction() const{ return max_hp <= 0 ? 0.0 : static_cast<double>(hp) / max_hp; }
};

// A choice request from the engine, for one player.
struct Request{
    bool wait = false;
    bool team_preview = false;
    std::vector<bool> force_switch;
    std::vector<std::optional<ActiveSlot>> active;
    std::vector<SidePokemon> pokemon;
    std::string side_id;

    [[nodiscard]]
    bool needs_switch() const{
        for (bool b : force_switch) if (b) return true;
        return false;
    }
};

[[nodiscard]]
Result<Request> parse_request(const ojson& json);

// Showdown's packed team format, with each Pokemon's build and stat points.
[[nodiscard]]
Result<std::string> pack_team(const Dex& dex, const BuildTeam& team);
