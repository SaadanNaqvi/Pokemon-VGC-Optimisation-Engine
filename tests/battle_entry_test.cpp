#include <gtest/gtest.h>

#include "common/battle_parser.hpp"
#include "common/types.hpp"

namespace{
    BattleEntry make_battle(const std::string& winner){
        BattleEntry b;
        b.player1 = "Ash";
        b.player2 = "Gary";
        b.rating1 = 1500;
        b.rating2 = 1400;
        b.sheet1 = true;
        b.team1.emplace_back("Garchomp");
        b.team2.emplace_back("Rotom");
        b.winner = winner;
        return b;
    }
}

TEST(Side, OpponentAndNames){
    EXPECT_EQ(opponent(Side::P1), Side::P2);
    EXPECT_EQ(opponent(Side::P2), Side::P1);
    EXPECT_EQ(side_name(Side::P1), "p1");
    EXPECT_EQ(side_name(Side::P2), "p2");
}

TEST(Side, ParsesLogSideNames){
    EXPECT_EQ(side_from("p1"), Side::P1);
    EXPECT_EQ(side_from("p2"), Side::P2);
    EXPECT_FALSE(side_from("p3").has_value());
    EXPECT_FALSE(side_from("").has_value());
    EXPECT_FALSE(side_from("p1a").has_value());
}

TEST(BattleEntrySides, PerSideAccessors){
    const BattleEntry b = make_battle("Ash");
    EXPECT_EQ(b.player(Side::P1), "Ash");
    EXPECT_EQ(b.player(Side::P2), "Gary");
    EXPECT_EQ(b.rating(Side::P1), 1500);
    EXPECT_EQ(b.rating(Side::P2), 1400);
    EXPECT_TRUE(b.has_sheet(Side::P1));
    EXPECT_FALSE(b.has_sheet(Side::P2));
    EXPECT_EQ(b.team(Side::P1)[0].name(), "Garchomp");
    EXPECT_EQ(b.team(Side::P2)[0].name(), "Rotom");
}

TEST(BattleEntryWinner, MatchesWinnerNameToASide){
    const BattleEntry p1 = make_battle("Ash");
    EXPECT_EQ(p1.winner_side(), Side::P1);
    EXPECT_TRUE(p1.won(Side::P1));
    EXPECT_FALSE(p1.won(Side::P2));

    const BattleEntry p2 = make_battle("Gary");
    EXPECT_EQ(p2.winner_side(), Side::P2);
    EXPECT_TRUE(p2.won(Side::P2));
    EXPECT_FALSE(p2.won(Side::P1));
}

TEST(BattleEntryWinner, NoWinnerMeansNobodyWon){
    for (const char* winner : {"", "Someone Else"}){
        const BattleEntry b = make_battle(winner);
        EXPECT_FALSE(b.winner_side().has_value()) << winner;
        EXPECT_FALSE(b.won(Side::P1)) << winner;
        EXPECT_FALSE(b.won(Side::P2)) << winner;
    }
}

TEST(BattleEntryWinner, WorksOnAParsedLog){
    const auto b = parse_battle_log(
        "|player|p1|Ash|1|1500\n|player|p2|Gary|2|1400\n"
        "|poke|p1|Garchomp, L50|\n|poke|p2|Rotom, L50|\n"
        "|switch|p1a: Chompy|Garchomp, L50|100/100\n|switch|p2a: Rotom|Rotom, L50|100/100\n"
        "|win|Gary\n");
    ASSERT_TRUE(b);
    EXPECT_EQ(b->winner_side(), Side::P2);
    EXPECT_TRUE(b->won(Side::P2));
    EXPECT_EQ(b->player(*b->winner_side()), "Gary");
}

TEST(BattleEntryMega, OnlyTheMonThatMegaEvolvedOnThatSide){
    BattleEntry b = make_battle("Ash");
    b.team1.emplace_back("Delphox");
    BattleEvent mega;
    mega.player = "p1";
    mega.pokemon = "Delphox";
    mega.event = "mega";
    b.events.push_back(mega);

    EXPECT_TRUE(b.mega_evolved(Side::P1, b.team1[1]));
    EXPECT_FALSE(b.mega_evolved(Side::P1, b.team1[0]));
    EXPECT_FALSE(b.mega_evolved(Side::P2, b.team1[1]));
}

TEST(BattleEntryMega, IgnoresOtherEventsForTheSamePokemon){
    BattleEntry b = make_battle("Ash");
    BattleEvent move;
    move.player = "p1";
    move.pokemon = "Garchomp";
    move.event = "move";
    b.events.push_back(move);
    EXPECT_FALSE(b.mega_evolved(Side::P1, b.team1[0]));
}

TEST(BattleEntryMega, MatchesTheRealReplay){
    const auto b = parse_battle_log(
        "|player|p1|Ash|1|1500\n|player|p2|Gary|2|1400\n"
        "|poke|p1|Delphox, L50, F|\n|poke|p1|Garchomp, L50|\n|poke|p2|Rotom, L50|\n"
        "|switch|p1a: Fox|Delphox, L50, F|100/100\n|switch|p1b: Chompy|Garchomp, L50|100/100\n"
        "|switch|p2a: Rotom|Rotom, L50|100/100\n"
        "|turn|1\n|-mega|p1a: Fox|Delphox|Delphoxite\n");
    ASSERT_TRUE(b);
    EXPECT_TRUE(b->mega_evolved(Side::P1, b->team1[0]));
    EXPECT_FALSE(b->mega_evolved(Side::P1, b->team1[1]));
}
