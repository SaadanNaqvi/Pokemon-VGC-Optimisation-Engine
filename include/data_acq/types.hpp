#pragma once

#include <string>
#include <vector>

// One legal species / forme from Showdown's Champions data.
struct PokemonEntry {
    std::string id;        // Showdown id, e.g. "charizardmegax"
    std::string name;      // display name, e.g. "Charizard-Mega-X"
    int dex_num = 0;
    std::string species;   // base species, e.g. "Charizard"
    std::string form;      // forme suffix without base name, e.g. "Mega-X" ("" for base)
    bool is_mega = false;
    bool battle_only = false; // only exists mid-battle (e.g. Aegislash-Blade)
};

struct ReplayEntry {
    std::string id;
    std::string format;
    std::vector<std::string> players;
    int rating = 0; // 0 = unrated / unknown
    long long upload_time = 0; // unix seconds
};

struct PokemonSet {
    std::string species;
    std::string item;
    std::string ability;
    std::vector<std::string> moves;
    std::string nature;
    std::string gender;
    bool brought = false; // actually appeared in the battle (you bring 4 of 6)
    bool lead = false; // one of the two starting Pokemon
};

struct BattleEvent {
    int turn = 0;          
    std::string player;    
    std::string pokemon;   
    std::string event;    
    std::string move;
    std::string target;
};

struct BattleEntry {
    std::string id;
    std::string format;
    int game_number = 0;   
    int turns = 0;

    std::string player1;
    std::string player2;
    int rating1 = 0;       
    int rating2 = 0;
    std::string winner;    

    // Teams always list the 6 species from team preview. Items/abilities/moves are only
    // filled in when that player shared an open team sheet (always in Bo3, optional otherwise).
    std::vector<PokemonSet> team1;
    std::vector<PokemonSet> team2;
    bool sheet1 = false;
    bool sheet2 = false;

    std::vector<BattleEvent> events;
};
