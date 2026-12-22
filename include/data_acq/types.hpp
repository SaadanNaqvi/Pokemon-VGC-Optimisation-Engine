#pragma once

#include <string>
#include <vector>

struct PokemonEntry {
    std::string dex_num;
    std::string species;
    std::string form;
};

struct ReplayEntry {
    std::string id;
    std::string format;
    std::vector<std::string> players;
    int rating = 0;
    long long upload_time = 0;
};

struct BattleEntry {
    std::string id;
    std::string player1;
    std::string player2;
    std::string winner;
    std::vector<std::string> battle_log;
};

struct BattleEvent {
    int turn = 0;
    std::string player;
    std::string pokemon;
    std::string event;
    std::string move;
    std::string target;
};
