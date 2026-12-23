#include <gtest/gtest.h>

#include "analysis/stats.hpp"

namespace{
    Pokemon member(const char* name, bool brought = true){
        Pokemon p(name);
        if (brought) p.mark_brought(false);
        return p;
    }

    BattleEntry battle(const std::string& winner, Team team1, Team team2){
        static int next = 0;
        BattleEntry b;
        b.id = "b" + std::to_string(++next);
        b.player1 = "Ash";
        b.player2 = "Gary";
        b.winner = winner;
        b.team1 = std::move(team1);
        b.team2 = std::move(team2);
        return b;
    }
}

TEST(Matchups, EmptyInputGivesEmptyTable){
    EXPECT_TRUE(compute_matchups({}).empty());
}

TEST(Matchups, BothDirectionsAreRecordedWithOppositeResults){
    const auto m = compute_matchups({battle("Ash", {member("Garchomp")}, {member("Rotom")})});

    const MatchupStats* ab = find_matchup(m, "Garchomp", "Rotom");
    const MatchupStats* ba = find_matchup(m, "Rotom", "Garchomp");
    ASSERT_NE(ab, nullptr);
    ASSERT_NE(ba, nullptr);
    EXPECT_EQ(ab->games, 1);
    EXPECT_EQ(ab->wins, 1);
    EXPECT_EQ(ba->games, 1);
    EXPECT_EQ(ba->wins, 0);
}

TEST(Matchups, AccumulatesAcrossBattlesAndSides){
    const auto m = compute_matchups({
        battle("Ash", {member("Garchomp")}, {member("Rotom")}),
        battle("Ash", {member("Rotom")}, {member("Garchomp")}),
        battle("Gary", {member("Garchomp")}, {member("Rotom")}),
    });

    const MatchupStats* s = find_matchup(m, "Garchomp", "Rotom");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->games, 3);
    EXPECT_EQ(s->wins, 1);
    EXPECT_NEAR(s->win_rate(), 1.0 / 3.0, 1e-9);
}

TEST(Matchups, OnlyBroughtPokemonMeet){
    const auto m = compute_matchups({battle("Ash", {member("Garchomp"), member("Sneasler", false)}, {member("Rotom")})});
    EXPECT_NE(find_matchup(m, "Garchomp", "Rotom"), nullptr);
    EXPECT_EQ(find_matchup(m, "Sneasler", "Rotom"), nullptr);
}

TEST(Matchups, EveryBroughtPairOnOppositeSidesMeets){
    const auto m = compute_matchups({battle("Ash", {member("Garchomp"), member("Sneasler")}, {member("Rotom"), member("Whimsicott")})});
    for (const char* a : {"Garchomp", "Sneasler"}){
        for (const char* b : {"Rotom", "Whimsicott"}){
            ASSERT_NE(find_matchup(m, a, b), nullptr) << a << " vs " << b;
        }
    }
    EXPECT_EQ(find_matchup(m, "Garchomp", "Sneasler"), nullptr);
}

TEST(Matchups, MirrorMatchCountsOnceAsHalfAWin){
    const auto m = compute_matchups({
        battle("Ash", {member("Garchomp")}, {member("Garchomp")}),
        battle("Gary", {member("Garchomp")}, {member("Garchomp")}),
        battle("Ash", {member("Garchomp")}, {member("Garchomp")}),
    });
    const MatchupStats* s = find_matchup(m, "Garchomp", "Garchomp");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->games, 3);
    EXPECT_DOUBLE_EQ(s->win_rate(), 0.5);
    EXPECT_EQ(m.size(), 1u);
}

TEST(Matchups, MirrorDoesNotAffectOtherPairs){
    const auto m = compute_matchups({battle("Ash", {member("Garchomp"), member("Rotom")}, {member("Garchomp")})});
    const MatchupStats* rg = find_matchup(m, "Rotom", "Garchomp");
    ASSERT_NE(rg, nullptr);
    EXPECT_EQ(rg->games, 1);
    EXPECT_EQ(rg->wins, 1);
    EXPECT_EQ(find_matchup(m, "Garchomp", "Garchomp")->games, 1);
}

TEST(Matchups, CosmeticFormesShareOneKey){
    const auto m = compute_matchups({battle("Ash", {member("Vivillon-Pokeball")}, {member("Rotom")})});
    EXPECT_NE(find_matchup(m, "Vivillon", "Rotom"), nullptr);
    EXPECT_EQ(find_matchup(m, "Vivillon-Pokeball", "Rotom"), nullptr);
}

TEST(Matchups, GamesWithoutAWinnerAreIgnored){
    const auto m = compute_matchups({battle("", {member("Garchomp")}, {member("Rotom")})});
    EXPECT_TRUE(m.empty());
}

TEST(Matchups, FindMatchupReturnsNullForUnknownPokemon){
    const auto m = compute_matchups({battle("Ash", {member("Garchomp")}, {member("Rotom")})});
    EXPECT_EQ(find_matchup(m, "Pikachu", "Rotom"), nullptr);
    EXPECT_EQ(find_matchup(m, "Garchomp", "Pikachu"), nullptr);
}

TEST(MatchupStats, WinRateIsZeroWithNoGames){
    EXPECT_EQ(MatchupStats{}.win_rate(), 0.0);
}

TEST(MatchupClusters, SeparateGamesAreSeparateUnits){
    const auto m = compute_matchups({
        battle("Ash", {member("Garchomp")}, {member("Rotom")}),
        battle("Ash", {member("Garchomp")}, {member("Rotom")}),
    });
    EXPECT_EQ(find_matchup(m, "Garchomp", "Rotom")->clusters, 2);
    EXPECT_EQ(find_matchup(m, "Rotom", "Garchomp")->clusters, 2);
}

TEST(MatchupClusters, GamesOfOneSeriesCountAsOneUnit){
    BattleEntry a = battle("Ash", {member("Garchomp")}, {member("Rotom")});
    a.series_id = "series-1";
    BattleEntry b = battle("Gary", {member("Garchomp")}, {member("Rotom")});
    b.series_id = "series-1";

    const auto m = compute_matchups({a, b});
    const MatchupStats* s = find_matchup(m, "Garchomp", "Rotom");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->games, 2);
    EXPECT_EQ(s->clusters, 1);
    EXPECT_NEAR(s->win_interval().low, 0.0, 1.0);
    EXPECT_GT(s->win_interval().high - s->win_interval().low, 0.5);
}

TEST(MatchupClusters, MirrorGamesAreClusteredToo){
    BattleEntry a = battle("Ash", {member("Garchomp")}, {member("Garchomp")});
    a.series_id = "series-1";
    BattleEntry b = battle("Gary", {member("Garchomp")}, {member("Garchomp")});
    b.series_id = "series-1";

    const auto m = compute_matchups({a, b});
    const MatchupStats* s = find_matchup(m, "Garchomp", "Garchomp");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->games, 2);
    EXPECT_EQ(s->clusters, 1);
}

TEST(MatchupStats, NoGamesGivesTheWholeRange){
    const Interval i = MatchupStats{}.win_interval();
    EXPECT_EQ(i.low, 0.0);
    EXPECT_EQ(i.high, 1.0);
}
