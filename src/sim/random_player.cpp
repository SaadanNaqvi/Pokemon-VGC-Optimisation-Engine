#include <algorithm>
#include <numeric>

#include "sim/player.hpp"

int RandomPlayer::pick(int count){
    return std::uniform_int_distribution<int>(0, count - 1)(rng_);
}

std::string RandomPlayer::choose(const Request& request){
    if (request.team_preview){
        std::vector<int> order(request.pokemon.size());
        std::iota(order.begin(), order.end(), 1);
        std::shuffle(order.begin(), order.end(), rng_);
        std::string choice = "team ";
        for (size_t i = 0; i < std::min<size_t>(4, order.size()); i++) choice += std::to_string(order[i]);
        return choice;
    }

    std::vector<bool> taken(request.pokemon.size(), false);
    const auto bench = [&](){
        std::vector<int> slots;
        for (size_t j = 0; j < request.pokemon.size(); j++){
            if (!request.pokemon[j].active && !request.pokemon[j].fainted && !taken[j]) slots.push_back(static_cast<int>(j));
        }
        return slots;
    };

    std::string choice;
    const auto add = [&](const std::string& part){
        if (!choice.empty()) choice += ", ";
        choice += part;
    };

    if (request.needs_switch()){
        for (bool must : request.force_switch){
            if (!must){
                add("pass");
                continue;
            }
            const std::vector<int> options = bench();
            if (options.empty()){
                add("pass");
                continue;
            }
            const int slot = options[static_cast<size_t>(pick(static_cast<int>(options.size())))];
            taken[static_cast<size_t>(slot)] = true;
            add("switch " + std::to_string(slot + 1));
        }
        return choice;
    }

    for (size_t i = 0; i < request.active.size(); i++){
        const bool dead = i >= request.pokemon.size() || request.pokemon[i].fainted || request.pokemon[i].commanding;
        if (dead || !request.active[i]){
            add("pass");
            continue;
        }
        const ActiveSlot& slot = *request.active[i];
        std::vector<int> usable;
        for (size_t j = 0; j < slot.moves.size(); j++){
            if (!slot.moves[j].disabled) usable.push_back(static_cast<int>(j));
        }
        if (usable.empty()){
            add("move 1");
            continue;
        }
        const int j = usable[static_cast<size_t>(pick(static_cast<int>(usable.size())))];
        std::string part = "move " + std::to_string(j + 1);
        const std::string& target = slot.moves[static_cast<size_t>(j)].target;
        const size_t ally = (i ^ 1);
        const bool has_ally = request.active.size() > 1 && ally < request.pokemon.size() && !request.pokemon[ally].fainted;
        if (request.active.size() > 1){
            if (target == "normal" || target == "any" || target == "adjacentFoe") part += " " + std::to_string(1 + pick(2));
            else if (target == "adjacentAlly") part += " -" + std::to_string(ally + 1);
            else if (target == "adjacentAllyOrSelf") part += " -" + std::to_string(has_ally ? 1 + pick(2) : static_cast<int>(i) + 1);
        }
        add(part);
    }
    return choice;
}
