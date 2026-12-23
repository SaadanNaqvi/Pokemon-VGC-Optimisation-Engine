#pragma once

#include <string>
#include <string_view>
#include <unordered_map>

#include "common/battle_text.hpp"
#include "common/error_handler.hpp"
#include "common/types.hpp"

class BattleBuilder{
    public:
        explicit BattleBuilder(std::string_view id, std::string_view format);

        void feed(std::string_view line);

        [[nodiscard]]
        Result<BattleEntry> finish() &&;

    private:
        using Handler = void (BattleBuilder::*)(const LogLine&);

        BattleEntry out_;
        int turn_ = 0;
        TeamList preview1_, preview2_;
        std::unordered_map<std::string, size_t> slot_;
        std::unordered_map<std::string, std::string> display_;

        static const std::unordered_map<std::string_view, Handler>& handlers();
        static std::string key_of(std::string_view ident);

        TeamList* team_for(std::string_view side);
        TeamList* preview_for(std::string_view side);
        std::string resolve(std::string_view ident) const;
        void adopt_previews();
        void push_event(std::string_view event, std::string_view player, std::string pokemon, std::string move = {}, std::string target = {});
        void push_ident_event(std::string_view event, const LogLine& l);

        void on_uhtml(const LogLine& l);
        void on_player(const LogLine& l);
        void on_poke(const LogLine& l);
        void on_showteam(const LogLine& l);
        void on_turn(const LogLine& l);
        void on_switch(const LogLine& l);
        void on_move(const LogLine& l);
        void on_faint(const LogLine& l);
        void on_mega(const LogLine& l);
        void on_win(const LogLine& l);
};
