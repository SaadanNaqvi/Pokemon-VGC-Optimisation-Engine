#include <unordered_map>

#include "common/battle_loader.hpp"

Result<std::unordered_map<std::string, size_t>> get_usage_matrix(){
    std::unordered_map<std::string, size_t> usage_matrix;
    Result<std::vector<BattleEntry>> battles = load_battles();
    if(!battles) return std::unexpected(Error{ErrorCode::Io, "No Battles"});



    return {};
}