#include "sim/paste.hpp"

#include <sstream>

#include "common/util.hpp"

namespace{
    std::string trim(const std::string& s){
        const size_t begin = s.find_first_not_of(" \t\r\n");
        if (begin == std::string::npos) return "";
        const size_t end = s.find_last_not_of(" \t\r\n");
        return s.substr(begin, end - begin + 1);
    }

    bool starts_with(const std::string& s, const std::string& prefix){
        return s.rfind(prefix, 0) == 0;
    }

    bool ends_with(const std::string& s, const std::string& suffix){
        return s.size() >= suffix.size() && s.compare(s.size() - suffix.size(), suffix.size(), suffix) == 0;
    }

    // "Nickname (Species) (F) @ Item" -> species and item
    void parse_header(const std::string& line, Build& build){
        const size_t at = line.find(" @ ");
        std::string name = trim(at == std::string::npos ? line : line.substr(0, at));
        build.item = at == std::string::npos ? "" : to_id(line.substr(at + 3));
        if (ends_with(name, " (M)") || ends_with(name, " (F)")) name = trim(name.substr(0, name.size() - 4));
        if (ends_with(name, ")")){
            const size_t open = name.rfind(" (");
            if (open != std::string::npos) name = name.substr(open + 2, name.size() - open - 3);
        }
        build.species = name;
    }

    Result<void> check(const Dex& dex, const Build& build){
        if (!dex.species(build.species)) return std::unexpected(Error{ErrorCode::Parse, "unknown Pokémon '" + build.species + "' in the pasted team"});
        if (build.moves.empty()) return std::unexpected(Error{ErrorCode::Parse, build.species + " has no moves in the pasted team"});
        for (const std::string& move : build.moves){
            if (!dex.move(move)) return std::unexpected(Error{ErrorCode::Parse, "unknown move '" + move + "' on " + build.species});
        }
        return {};
    }
}

Result<BuildTeam> parse_paste(const Dex& dex, const std::string& text){
    BuildTeam team;
    Build current;
    bool open = false;

    const auto finish = [&]() -> Result<void>{
        if (!open) return {};
        if (auto r = check(dex, current); !r) return r;
        team.push_back(std::move(current));
        current = Build{};
        open = false;
        return {};
    };

    std::istringstream in(text);
    std::string raw;
    while (std::getline(in, raw)){
        const std::string line = trim(raw);
        if (line.empty()){
            if (auto r = finish(); !r) return std::unexpected(r.error());
            continue;
        }
        if (!open){
            parse_header(line, current);
            current.nature = "serious";
            open = true;
        }
        else if (starts_with(line, "Ability:")) current.ability = to_id(line.substr(8));
        else if (ends_with(line, " Nature")) current.nature = to_id(line.substr(0, line.size() - 7));
        else if (line[0] == '-') current.moves.push_back(to_id(line.substr(1)));
    }
    if (auto r = finish(); !r) return std::unexpected(r.error());

    if (team.empty()) return std::unexpected(Error{ErrorCode::Parse, "no Pokémon found in the pasted team"});
    if (team.size() > 6) return std::unexpected(Error{ErrorCode::Parse, "a team has at most 6 Pokémon, the paste has " + std::to_string(team.size())});
    return team;
}
