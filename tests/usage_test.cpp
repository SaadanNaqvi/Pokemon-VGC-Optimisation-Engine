#include <gtest/gtest.h>

#include "analysis/usage.hpp"

namespace{
    Pokemon member(const char* name, bool brought = false, bool lead = false){
        Pokemon p(name);
        if (brought) p.mark_brought(lead);
        return p;
    }

    BattleEntry battle(const std::string& winner){
        BattleEntry b;
        b.player1 = "Ash";
        b.player2 = "Gary";
        b.winner = winner;
        return b;
    }

    BattleEvent mega_event(const char* side, const char* name){
        BattleEvent e;
        e.event = "mega";
        e.player = side;
        e.pokemon = name;
        return e;
    }

    std::vector<BattleEntry> sample(){
        BattleEntry a = battle("Ash");
        a.team1 = {member("Garchomp", true, true), member("Rotom-Wash")};
        a.team2 = {member("Whimsicott", true, true)};
        a.events.push_back(mega_event("p1", "Garchomp"));

        BattleEntry b = battle("Gary");
        b.team1 = {member("Garchomp", true, false), member("Vivillon-Pokeball", true, true)};
        b.team2 = {member("Whimsicott", true, false), member("Vivillon", true, false)};

        BattleEntry c = battle("");
        c.team1 = {member("Garchomp", true, true)};
        c.team2 = {member("Rotom")};

        return {a, b, c};
    }
}

TEST(Usage, EmptyInputGivesEmptyTable){
    EXPECT_TRUE(compute_usage({}).empty());
}

TEST(Usage, CountsTeamUsedLeadMegaAndResults){
    const UsageTable usage = compute_usage(sample());
    const UsageStats& g = usage.at("Garchomp");
    EXPECT_EQ(g.in_team, 3);
    EXPECT_EQ(g.used, 3);
    EXPECT_EQ(g.lead, 2);
    EXPECT_EQ(g.mega_used, 1);
    EXPECT_EQ(g.wins, 1);
    EXPECT_EQ(g.losses, 1);
}

TEST(Usage, GamesWithoutAWinnerAddNeitherWinNorLoss){
    const UsageTable usage = compute_usage(sample());
    const UsageStats& g = usage.at("Garchomp");
    EXPECT_EQ(g.used, 3);
    EXPECT_EQ(g.wins + g.losses, 2);
}

TEST(Usage, OnTeamButNotBroughtOnlyCountsInTeam){
    const UsageTable usage = compute_usage(sample());
    const UsageStats& r = usage.at("Rotom-Wash");
    EXPECT_EQ(r.in_team, 1);
    EXPECT_EQ(r.used, 0);
    EXPECT_EQ(r.wins + r.losses, 0);
}

TEST(Usage, BothSidesAreCountedWithTheirOwnResult){
    const UsageTable usage = compute_usage(sample());
    const UsageStats& w = usage.at("Whimsicott");
    EXPECT_EQ(w.in_team, 2);
    EXPECT_EQ(w.lead, 1);
    EXPECT_EQ(w.wins, 1);
    EXPECT_EQ(w.losses, 1);
}

TEST(Usage, CosmeticFormesShareOneKey){
    const UsageTable usage = compute_usage(sample());
    EXPECT_EQ(usage.count("Vivillon-Pokeball"), 0u);
    EXPECT_EQ(usage.at("Vivillon").in_team, 2);
}

TEST(Usage, WinRateIsWinsOverGamesWithAResult){
    UsageStats u;
    EXPECT_EQ(u.win_rate(), 0.0);
    u.wins = 3;
    u.losses = 1;
    EXPECT_DOUBLE_EQ(u.win_rate(), 0.75);
}
