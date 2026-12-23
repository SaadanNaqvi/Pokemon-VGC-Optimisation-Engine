#include <gtest/gtest.h>

#include "common/battle_text.hpp"

using namespace battle_text;

TEST(LogLine, SplitsIntoFields){
    const LogLine l("|switch|p1a: Nick|Species, L50|100/100");
    EXPECT_EQ(l.type(), "switch");
    EXPECT_EQ(l.field(2), "p1a: Nick");
    EXPECT_EQ(l.field(4), "100/100");
    EXPECT_EQ(l.size(), 5u);
}

TEST(LogLine, OutOfRangeFieldIsEmpty){
    const LogLine l("|turn|3");
    EXPECT_TRUE(l.field(99).empty());
}

TEST(IdentHelpers, SideAndNick){
    EXPECT_EQ(side_of("p1a: Garchomp"), "p1");
    EXPECT_EQ(side_of(""), "");
    EXPECT_EQ(nick_of("p1a: Garchomp"), "Garchomp");
    EXPECT_EQ(nick_of("Garchomp"), "Garchomp");
    EXPECT_EQ(nick_of("p2b: A: B"), "A: B");
}

TEST(IdentHelpers, SpeciesAndBase){
    EXPECT_EQ(species_of("Garchomp, L50, M"), "Garchomp");
    EXPECT_EQ(species_of("Garchomp"), "Garchomp");
    EXPECT_EQ(base_species("Rotom-Wash"), "Rotom");
    EXPECT_EQ(base_species("Garchomp"), "Garchomp");
}

TEST(ToInt, ReadsLeadingInteger){
    EXPECT_EQ(to_int("1500"), 1500);
    EXPECT_EQ(to_int("2 of 3"), 2);
    EXPECT_EQ(to_int("-5"), -5);
}

TEST(ToInt, NonNumbersAreZero){
    EXPECT_EQ(to_int(""), 0);
    EXPECT_EQ(to_int("abc"), 0);
}

TEST(Normalise, LowercasesAndDropsPunctuation){
    EXPECT_EQ(normalise("Mr. Mime-Galar"), "mrmimegalar");
}

TEST(ParseTeam, ReadsEveryField){
    const auto team = parse_team("Chompy|Garchomp|LifeOrb|RoughSkin|Earthquake,Protect|Jolly||M|||50]Rotom||Sitrus|Levitate|Thunderbolt|Bold||F|||50");
    ASSERT_EQ(team.size(), 2u);

    EXPECT_EQ(team[0].species, "Garchomp");
    EXPECT_EQ(team[0].item, "LifeOrb");
    EXPECT_EQ(team[0].ability, "RoughSkin");
    EXPECT_EQ(team[0].moves, (std::vector<std::string>{"Earthquake", "Protect"}));
    EXPECT_EQ(team[0].nature, "Jolly");
    EXPECT_EQ(team[0].gender, "M");
}

TEST(ParseTeam, BlankSpeciesFallsBackToNick){
    const auto team = parse_team("Rotom||Sitrus|Levitate|Thunderbolt|Bold||F|||50");
    ASSERT_EQ(team.size(), 1u);
    EXPECT_EQ(team[0].species, "Rotom");
    EXPECT_EQ(team[0].gender, "F");
}

TEST(ParseTeam, SkipsTruncatedMembersAndEmptyInput){
    EXPECT_TRUE(parse_team("").empty());
    EXPECT_TRUE(parse_team("a|b|c").empty());
}

namespace{
    TeamList make_team(std::initializer_list<const char*> species){
        TeamList team;
        for (const char* s : species){
            PokemonSet p;
            p.species = s;
            team.push_back(p);
        }
        return team;
    }
}

TEST(ClaimSlot, ExactMatchMarksBroughtAndLead){
    TeamList team = make_team({"Garchomp", "Rotom-Wash"});
    const auto i = claim_slot(team, "Rotom-Wash", true);
    ASSERT_TRUE(i.has_value());
    EXPECT_EQ(*i, 1u);
    EXPECT_TRUE(team[1].brought);
    EXPECT_TRUE(team[1].lead);
    EXPECT_FALSE(team[0].brought);
}

TEST(ClaimSlot, FallsBackToBaseSpecies){
    TeamList team = make_team({"Garchomp", "Rotom"});
    const auto i = claim_slot(team, "Rotom-Wash", false);
    ASSERT_TRUE(i.has_value());
    EXPECT_EQ(*i, 1u);
    EXPECT_FALSE(team[1].lead);
}

TEST(ClaimSlot, PrefersExactOverBase){
    TeamList team = make_team({"Rotom", "Rotom-Wash"});
    EXPECT_EQ(claim_slot(team, "Rotom-Wash", false), 1u);
}

TEST(ClaimSlot, EachMemberCanOnlyBeClaimedOnce){
    TeamList team = make_team({"Rotom-Wash", "Rotom"});
    EXPECT_EQ(claim_slot(team, "Rotom-Wash", false), 0u);
    EXPECT_EQ(claim_slot(team, "Rotom-Wash", false), 1u);
    EXPECT_FALSE(claim_slot(team, "Rotom-Wash", false).has_value());
}

TEST(ClaimSlot, UnknownSpeciesIsNullopt){
    TeamList team = make_team({"Garchomp"});
    EXPECT_FALSE(claim_slot(team, "Pikachu", false).has_value());
    EXPECT_FALSE(team[0].brought);
}
