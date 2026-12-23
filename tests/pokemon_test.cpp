#include <gtest/gtest.h>

#include "common/pokemon.hpp"
#include "common/pokemon_json.hpp"

TEST(PokemonIdentity, PlainSpecies){
    const Pokemon p("Garchomp");
    EXPECT_EQ(p.name(), "Garchomp");
    EXPECT_EQ(p.id(), "garchomp");
    EXPECT_EQ(p.species(), "Garchomp");
    EXPECT_EQ(p.form(), "");
    EXPECT_FALSE(p.is_mega());
}

TEST(PokemonIdentity, SplitsSpeciesAndForm){
    const Pokemon p("Charizard-Mega-X");
    EXPECT_EQ(p.id(), "charizardmegax");
    EXPECT_EQ(p.species(), "Charizard");
    EXPECT_EQ(p.form(), "Mega-X");
    EXPECT_TRUE(p.is_mega());

    EXPECT_EQ(Pokemon("Rotom-Wash").species(), "Rotom");
    EXPECT_EQ(Pokemon("Tauros-Paldea-Blaze").form(), "Paldea-Blaze");
    EXPECT_EQ(Pokemon("Indeedee-F").form(), "F");
}

TEST(PokemonIdentity, MegaFormeCanComeAfterAGenderSuffix){
    EXPECT_TRUE(Pokemon("Meowstic-F-Mega").is_mega());
    EXPECT_FALSE(Pokemon("Meganium").is_mega());
}

TEST(PokemonIdentity, HyphenatedSpeciesAreNotSplit){
    EXPECT_EQ(Pokemon("Ho-Oh").species(), "Ho-Oh");
    EXPECT_EQ(Pokemon("Ho-Oh").form(), "");
    EXPECT_EQ(Pokemon("Porygon-Z").species(), "Porygon-Z");
    EXPECT_EQ(Pokemon("Kommo-o").species(), "Kommo-o");
    EXPECT_EQ(Pokemon("Kommo-o-Totem").species(), "Kommo-o");
    EXPECT_EQ(Pokemon("Kommo-o-Totem").form(), "Totem");
}

TEST(PokemonIdentity, ExplicitSpeciesAndFormWin){
    const Pokemon p("Charizard-Mega-Y", "Charizard", "Mega-Y");
    EXPECT_EQ(p.species(), "Charizard");
    EXPECT_EQ(p.form(), "Mega-Y");
    EXPECT_EQ(p.id(), "charizardmegay");
}

TEST(PokemonIdentity, DefaultIsEmpty){
    const Pokemon p;
    EXPECT_TRUE(p.name().empty());
    EXPECT_FALSE(p.has_build());
    EXPECT_FALSE(p.brought());
}

TEST(PokemonIdentity, NameAndSpeciesMatchingIgnoresCaseAndPunctuation){
    const Pokemon p("Rotom-Wash");
    EXPECT_TRUE(p.is_named("rotomwash"));
    EXPECT_TRUE(p.is_named("Rotom-Wash"));
    EXPECT_FALSE(p.is_named("Rotom"));
    EXPECT_TRUE(p.is_species("Rotom"));
    EXPECT_FALSE(p.is_species("Garchomp"));
}

TEST(PokemonCanonicalName, FoldsCosmeticFormes){
    EXPECT_EQ(Pokemon("Vivillon-High Plains").canonical_name(), "Vivillon");
    EXPECT_EQ(Pokemon("Vivillon-Pokeball").canonical_name(), "Vivillon");
    EXPECT_EQ(Pokemon("Sinistcha-Masterpiece").canonical_name(), "Sinistcha");
    EXPECT_EQ(Pokemon("Maushold-Four").canonical_name(), "Maushold");
    EXPECT_EQ(Pokemon("Alcremie-Ruby-Cream").canonical_name(), "Alcremie");
    EXPECT_EQ(Pokemon("Florges-White").canonical_name(), "Florges");
}

TEST(PokemonCanonicalName, KeepsRealFormesAndMegas){
    EXPECT_EQ(Pokemon("Rotom-Wash").canonical_name(), "Rotom-Wash");
    EXPECT_EQ(Pokemon("Floette-Eternal").canonical_name(), "Floette-Eternal");
    EXPECT_EQ(Pokemon("Florges-Mega").canonical_name(), "Florges-Mega");
    EXPECT_EQ(Pokemon("Garchomp").canonical_name(), "Garchomp");
}

TEST(PokemonBuild, HasBuildOnlyWhenSomethingIsKnown){
    Pokemon p("Garchomp");
    EXPECT_FALSE(p.has_build());
    p.set_item("LifeOrb");
    EXPECT_TRUE(p.has_build());
}

TEST(PokemonBuild, MovesItemAndAbilityMatchLooselyAndAcceptShowdownIds){
    Pokemon p("Tinkaton");
    p.set_item("LifeOrb");
    p.set_ability("OwnTempo");
    p.set_moves({"GigatonHammer", "FakeOut", "Protect"});

    EXPECT_TRUE(p.has_move("Fake Out"));
    EXPECT_TRUE(p.has_move("fakeout"));
    EXPECT_FALSE(p.has_move("Play Rough"));
    EXPECT_TRUE(p.has_item("Life Orb"));
    EXPECT_FALSE(p.has_item("Leftovers"));
    EXPECT_TRUE(p.has_ability("Own Tempo"));
}

TEST(PokemonBuild, UnknownItemNeverMatchesAnEmptyQuery){
    const Pokemon p("Garchomp");
    EXPECT_FALSE(p.has_item(""));
    EXPECT_FALSE(p.has_ability(""));
    EXPECT_FALSE(p.has_move(""));
}

TEST(PokemonBattle, MarkBroughtSetsLeadOnlyWhenAsked){
    Pokemon a("Garchomp"), b("Rotom");
    a.mark_brought(true);
    b.mark_brought(false);
    EXPECT_TRUE(a.brought());
    EXPECT_TRUE(a.lead());
    EXPECT_TRUE(b.brought());
    EXPECT_FALSE(b.lead());
}

TEST(PokemonDex, RosterFields){
    Pokemon p("Charizard-Mega-X", "Charizard", "Mega-X");
    p.set_dex_num(6);
    p.set_battle_only(true);
    EXPECT_EQ(p.dex_num(), 6);
    EXPECT_TRUE(p.battle_only());
}

namespace{
    Team sample_team(){
        Team team;
        team.emplace_back("Garchomp");
        team.emplace_back("Rotom-Wash");
        team.emplace_back("Whimsicott");
        team[0].mark_brought(true);
        team[2].mark_brought(false);
        return team;
    }
}

TEST(TeamHelpers, BroughtAndLeadMembersKeepTeamOrder){
    const Team team = sample_team();
    const auto brought = brought_members(team);
    ASSERT_EQ(brought.size(), 2u);
    EXPECT_EQ(brought[0]->name(), "Garchomp");
    EXPECT_EQ(brought[1]->name(), "Whimsicott");

    const auto leads = lead_members(team);
    ASSERT_EQ(leads.size(), 1u);
    EXPECT_EQ(leads[0]->name(), "Garchomp");
}

TEST(TeamHelpers, FindMemberPrefersNameThenSpecies){
    const Team team = sample_team();
    ASSERT_NE(find_member(team, "rotomwash"), nullptr);
    EXPECT_EQ(find_member(team, "Rotom-Wash")->name(), "Rotom-Wash");
    EXPECT_EQ(find_member(team, "Rotom")->name(), "Rotom-Wash");
    EXPECT_EQ(find_member(team, "Pikachu"), nullptr);
}

TEST(PokemonJson, RoundTripKeepsEverything){
    Pokemon p("Rotom-Wash");
    p.set_item("Sitrus");
    p.set_ability("Levitate");
    p.set_nature("Bold");
    p.set_gender("F");
    p.set_moves({"Thunderbolt", "Protect"});
    p.mark_brought(true);

    const Pokemon back = ojson(p).get<Pokemon>();
    EXPECT_EQ(back.name(), "Rotom-Wash");
    EXPECT_EQ(back.species(), "Rotom");
    EXPECT_EQ(back.item(), "Sitrus");
    EXPECT_EQ(back.ability(), "Levitate");
    EXPECT_EQ(back.nature(), "Bold");
    EXPECT_EQ(back.gender(), "F");
    EXPECT_EQ(back.moves(), (std::vector<std::string>{"Thunderbolt", "Protect"}));
    EXPECT_TRUE(back.brought());
    EXPECT_TRUE(back.lead());
}

TEST(PokemonJson, KeyOrderAndNamesMatchTheOldFile){
    const ojson j = Pokemon("Garchomp");
    std::vector<std::string> keys;
    for (const auto& [k, v] : j.items()) keys.push_back(k);
    EXPECT_EQ(keys, (std::vector<std::string>{"species", "item", "ability", "moves", "nature", "gender", "brought", "lead"}));
    EXPECT_EQ(j["species"], "Garchomp");
}

TEST(PokemonJson, MissingFieldsUseDefaults){
    const Pokemon p = ojson::parse(R"({"species": "Garchomp"})").get<Pokemon>();
    EXPECT_EQ(p.name(), "Garchomp");
    EXPECT_FALSE(p.has_build());
    EXPECT_FALSE(p.brought());
}

TEST(PokemonJson, TeamSerialisesAsAnArray){
    Team team;
    team.emplace_back("Garchomp");
    team.emplace_back("Rotom");
    const ojson j(team);
    ASSERT_TRUE(j.is_array());
    EXPECT_EQ(j.size(), 2u);
    EXPECT_TRUE(ojson(Team{}).is_array());
}
