#include "sim/battle.hpp"

#include <cstdlib>
#include <iostream>

#include "sim/engine_process.hpp"

namespace{
    constexpr int kMaxInvalidChoices = 30;
    const char* const kNames[2] = {"A", "B"};

    // Lines everybody can see: after `|split|pN` there is a secret line and a public one.
    std::vector<std::string> public_lines(const std::vector<std::string>& lines){
        std::vector<std::string> out;
        for (size_t i = 0; i < lines.size(); i++){
            if (lines[i].rfind("|split|", 0) == 0){
                if (i + 2 < lines.size() && !lines[i + 2].empty()) out.push_back(lines[i + 2]);
                i += 2;
                continue;
            }
            if (!lines[i].empty()) out.push_back(lines[i]);
        }
        return out;
    }
}

Result<BattleResult> run_battle(const std::string& packed_a, const std::string& packed_b, Player& a, Player& b, const BattleOptions& options){
    auto started = EngineProcess::start(options.showdown_dir);
    if (!started) return std::unexpected(started.error());
    EngineProcess engine = std::move(*started);
    Player* players[2] = {&a, &b};

    const ojson start = {{"formatid", options.format_id}, {"seed", {options.seed, options.seed + 1, options.seed + 2, options.seed + 3}}};
    const std::string teams[2] = {packed_a, packed_b};
    if (auto r = engine.send(">start " + start.dump()); !r) return std::unexpected(r.error());
    for (int i = 0; i < 2; i++){
        const ojson player = {{"name", kNames[i]}, {"team", teams[i]}};
        if (auto r = engine.send(">player p" + std::to_string(i + 1) + " " + player.dump()); !r) return std::unexpected(r.error());
    }

    const bool debug = std::getenv("VGC_SIM_DEBUG") != nullptr;
    BattleResult result;
    bool finished = false;
    std::string last_choice[2];

    while (!finished){
        auto read = engine.read_message();
        if (!read) return std::unexpected(read.error());
        if (!*read) break;
        const EngineMessage& message = **read;
        if (debug) std::cerr << "<< " << (message.kind == EngineMessage::Kind::Update ? "update" : message.kind == EngineMessage::Kind::SideUpdate ? "sideupdate " + message.side : "end") << " (" << message.lines.size() << " lines)\n";

        if (message.kind == EngineMessage::Kind::End) break;

        if (message.kind == EngineMessage::Kind::Update){
            const std::vector<std::string> lines = public_lines(message.lines);
            for (const std::string& line : lines){
                if (debug && !line.empty()) std::cerr << "   " << line << '\n';
                if (line.rfind("|turn|", 0) == 0) result.turns = std::stoi(line.substr(6));
                else if (line.rfind("|win|", 0) == 0){
                    result.winner = line.substr(5) == kNames[0] ? 0 : 1;
                    finished = true;
                }
                else if (line == "|tie"){
                    result.winner = -1;
                    finished = true;
                }
                if (options.keep_log) result.log.push_back(line);
            }
            a.observe(lines);
            b.observe(lines);
            if (result.turns > options.max_turns){
                result.timed_out = true;
                break;
            }
            continue;
        }

        const int side = message.side == "p1" ? 0 : message.side == "p2" ? 1 : -1;
        if (side < 0) return std::unexpected(Error{ErrorCode::Parse, "engine sent an update for '" + message.side + "'"});
        for (const std::string& line : message.lines){
            if (line.rfind("|error|", 0) == 0){
                if (std::getenv("VGC_SIM_DEBUG")) std::cerr << "p" << side + 1 << " chose '" << last_choice[side] << "': " << line << '\n';
                if (++result.invalid_choices > kMaxInvalidChoices) return std::unexpected(Error{ErrorCode::Parse, "too many invalid choices, last '" + last_choice[side] + "': " + line});
                if (auto r = engine.send(">p" + std::to_string(side + 1) + " default"); !r) return std::unexpected(r.error());
                continue;
            }
            if (line.rfind("|request|", 0) != 0) continue;

            ojson json;
            try{
                json = ojson::parse(line.substr(9));
            }
            catch (const std::exception& e){
                return std::unexpected(Error{ErrorCode::Parse, std::string("bad request json: ") + e.what()});
            }
            const auto request = parse_request(json);
            if (!request) return std::unexpected(request.error());
            if (request->wait) continue;

            const std::string choice = players[side]->choose(*request);
            last_choice[side] = choice;
            if (debug) std::cerr << ">> p" << side + 1 << " " << choice << '\n';
            if (auto r = engine.send(">p" + std::to_string(side + 1) + " " + choice); !r) return std::unexpected(r.error());
        }
    }

    if (!finished && !result.timed_out) return std::unexpected(Error{ErrorCode::Parse, "the engine stopped before the battle ended"});
    return result;
}
