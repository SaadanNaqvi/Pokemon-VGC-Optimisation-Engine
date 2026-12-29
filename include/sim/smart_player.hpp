#pragma once

#include <array>
#include <memory>
#include <optional>
#include <set>
#include <string>
#include <unordered_map>
#include <vector>

#include "sim/calc.hpp"
#include "sim/player.hpp"

// Switches for the smart player's newer behaviours, so each can be measured on its own.
// Text form: "" = the defaults, "classic" = everything off (the first version of the bot), or a
// comma list of switches: "noswitch", "nofakeout", "nopreview", "nospeed", "noaware", "nolook", "noplan", "noadapt" turn a default off and
// "danger" turns the off-by-default one on.
struct SmartFeatures{
    bool switching = true; // switch out of bad matchups
    bool danger = false;   // discount attacks a faster foe would pre-empt, Protect more when threatened (measured worse on glass-cannon teams)
    bool fakeout = true;   // Fake Out only on the first turn out
    bool preview = true;   // pick the bring by individual strength plus a coverage tie-break
    bool speed = true;     // speed order in matchups and forced switches
    bool aware = true;     // speed abilities and Scarf, Intimidate reactions, Parting Shot, Tailwind by what it flips
    bool lookahead = true; // play our move pairs out against their likely replies
    bool plan = true;      // expect their switches, Tailwind, Trick Room and setup; score speed and boosts
    bool adapt = true;     // carry their bring, leads, Protects and switches into the next game of a Bo3

    [[nodiscard]]
    static Result<SmartFeatures> parse(const std::string& text);

    [[nodiscard]]
    static SmartFeatures classic(){ return {false, false, false, false, false, false, false, false, false}; }
};


void apply_intimidate(Mon& target);

class SmartPlayer : public Player{
    public:
        [[nodiscard]]
        static Result<std::unique_ptr<SmartPlayer>> create(const Dex& dex, const BuildTeam& mine, const BuildTeam& opponent, std::vector<int> bring = {}, SmartFeatures features = {});

        void observe(const std::vector<std::string>& lines) override;

        void new_game() override;

        [[nodiscard]]
        std::string choose(const Request& request) override;

    private:
        explicit SmartPlayer(const Dex& dex) : dex_(&dex){}

        struct SlotChoice{
            std::string text;
            double value = 0;
            int mega_gain = 0;
            bool can_mega = false;
        };

        [[nodiscard]]
        int own_index(const std::string& name) const;
        [[nodiscard]]
        int foe_index(const std::string& name) const;
        [[nodiscard]]
        Mon* mon_at(bool own, const std::string& name);

        [[nodiscard]]
        std::string choose_team(const Request& request);
        [[nodiscard]]
        std::string choose_switches(const Request& request);
        [[nodiscard]]
        std::string choose_moves(const Request& request);
        [[nodiscard]]
        std::string search_moves(const Request& request);
        [[nodiscard]]
        double tailwind_value(const Request& request) const;

        [[nodiscard]]
        SlotChoice choose_slot(const Request& request, size_t slot, std::array<double, 2>& committed);
        [[nodiscard]]
        double attack_value(const Mon& me, const MoveData& move, size_t slot, const Request& request, std::array<double, 2>& committed, int& target) const;
        [[nodiscard]]
        double support_value(const Mon& me, const MoveData& move, size_t slot, const Request& request, int& target) const;
        [[nodiscard]]
        double protect_value(const Mon& me, size_t slot) const;
        [[nodiscard]]
        double matchup(const Mon& mon) const;
        // How well a Pokemon does coming in now: its best hit on the foes, less what they do to it
        [[nodiscard]]
        double entry_score(const Mon& mon) const;
        [[nodiscard]]
        double speed_of(bool own, const Mon& mon) const;
        // True when a moves before b this turn (Trick Room reverses it, ties go to nobody)
        [[nodiscard]]
        bool moves_before(bool a_own, const Mon& a, const Mon& b) const;
        // Chance the Pokemon in `slot` is knocked out before it gets to act (only foes that move
        // first), or at all this turn when only_faster is false
        [[nodiscard]]
        double death_chance(const Mon& me, int my_priority, bool only_faster) const;
        [[nodiscard]]
        bool just_arrived(int own_index) const;
        [[nodiscard]]
        std::optional<std::string> consider_switch(const Request& request, size_t slot, double stay_value, std::vector<bool>& taken) const;

        [[nodiscard]]
        CalcContext context() const;
        [[nodiscard]]
        std::vector<int> alive_foe_slots() const;
        [[nodiscard]]
        double average_speed(bool own, const Request& request) const;
        void sync_with(const Request& request);

        const Dex* dex_;
        SmartFeatures features_;
        std::vector<Mon> own_;
        std::vector<Mon> foes_;
        BuildTeam own_builds_;
        BuildTeam foe_builds_;
        std::vector<int> bring_;
        std::string side_;
        std::array<int, 2> foe_active_{-1, -1};
        std::array<int, 2> own_active_{-1, -1};
        std::unordered_map<int, int> last_protect_;
        std::unordered_map<int, int> switched_in_;
        std::unordered_map<int, int> foe_protect_;
        std::unordered_map<int, int> foe_switched_in_;
        std::set<int> foe_seen_;     // their Pokemon shown this game
        std::set<int> foe_leads_;
        std::set<int> foe_brought_;  // shown in earlier games of this series
        std::set<int> foe_led_;
        int foe_turns_ = 0;          // turns their active Pokemon have had, over the series
        int foe_protects_ = 0;
        int foe_switches_ = 0;
        std::array<int, 2> tailwind_since_{0, 0};
        int trick_room_since_ = 0;
        int turn_ = 0;
        std::string weather_;
        std::string terrain_;
        bool trick_room_ = false;
        std::array<bool, 2> tailwind_{false, false};
};
