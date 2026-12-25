#include <gtest/gtest.h>

#include "analysis/pairs.hpp"

namespace{
    Pokemon member(const char* name, bool brought = true, bool lead = false){
        Pokemon p(name);
        if (brought) p.mark_brought(lead);
        return p;
    }

    BattleEntry battle(const std::string& winner){
        static int next = 0;
        BattleEntry b;
        b.id = "p" + std::to_string(++next);
        b.player1 = "Ash";
        b.player2 = "Gary";
        b.winner = winner;
        return b;
    }
}

TEST(PairKey, OrderIndependent){
    EXPECT_EQ(pair_key("Sneasler", "Incineroar"), "Incineroar+Sneasler");
    EXPECT_EQ(pair_key("Incineroar", "Sneasler"), pair_key("Sneasler", "Incineroar"));
}

TEST(ComputePairs, CountsBroughtPairsPerSide){
    BattleEntry a = battle("Ash");
    a.team1 = {member("Incineroar", true, true), member("Sneasler", true, true), member("Rillaboom"), member("Kingambit", false)};
    a.team2 = {member("Basculegion"), member("Staraptor")};

    const PairTable t = compute_pairs({a});
    EXPECT_EQ(t.size(), 4u);
    const PairStats* ps = find_pair(t, "Sneasler", "Incineroar");
    ASSERT_NE(ps, nullptr);
    EXPECT_EQ(ps->together, 1);
    EXPECT_EQ(ps->lead, 1);
    EXPECT_EQ(ps->wins, 1);
    EXPECT_EQ(ps->losses, 0);
    EXPECT_EQ(find_pair(t, "Incineroar", "Rillaboom")->lead, 0);
    EXPECT_EQ(find_pair(t, "Incineroar", "Kingambit"), nullptr);
    EXPECT_EQ(find_pair(t, "Sneasler", "Basculegion"), nullptr);
    EXPECT_EQ(find_pair(t, "Basculegion", "Staraptor")->losses, 1);
}

TEST(ComputePairs, NoWinnerCountsTogetherOnly){
    BattleEntry a = battle("");
    a.team1 = {member("Incineroar"), member("Sneasler")};
    const PairTable t = compute_pairs({a});
    const PairStats* ps = find_pair(t, "Incineroar", "Sneasler");
    ASSERT_NE(ps, nullptr);
    EXPECT_EQ(ps->together, 1);
    EXPECT_EQ(ps->wins + ps->losses, 0);
    EXPECT_EQ(ps->clusters, 0);
}

TEST(ComputePairs, SameSeriesIsOneCluster){
    BattleEntry a = battle("Ash");
    BattleEntry b = battle("Ash");
    a.series_id = b.series_id = "bo3-9";
    a.team1 = b.team1 = {member("Incineroar"), member("Sneasler")};
    const PairTable t = compute_pairs({a, b});
    const PairStats* ps = find_pair(t, "Incineroar", "Sneasler");
    ASSERT_NE(ps, nullptr);
    EXPECT_EQ(ps->wins, 2);
    EXPECT_EQ(ps->clusters, 1);
}

TEST(ComputePairs, CosmeticFormsDoNotPairWithThemselves){
    BattleEntry a = battle("Ash");
    a.team1 = {member("Vivillon-Pokeball"), member("Vivillon")};
    EXPECT_TRUE(compute_pairs({a}).empty());
}

TEST(PairStats, EmptyHasFullInterval){
    const PairStats p;
    EXPECT_EQ(p.win_rate(), 0.0);
    EXPECT_TRUE(p.win_interval().contains(0.5));
}
