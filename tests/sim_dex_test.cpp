#include "sim_support.hpp"

TEST(SimDex, LooksUpByNameOrId){
    REQUIRE_DEX(dex);
    const SpeciesData* s = dex->species("Indeedee-F");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->id, "indeedeef");
    EXPECT_EQ(dex->species("indeedeef"), s);
    EXPECT_EQ(dex->species("Nopemon"), nullptr);

    const MoveData* m = dex->move("Close Combat");
    ASSERT_NE(m, nullptr);
    EXPECT_EQ(m->type, "Fighting");
    EXPECT_EQ(m->power, 120);
    EXPECT_EQ(m->category, Category::Physical);
    EXPECT_TRUE(m->contact);
    EXPECT_EQ(m->self_boosts[2], -1);
    EXPECT_EQ(m->self_boosts[4], -1);
}

TEST(SimDex, ReadsSpeciesData){
    REQUIRE_DEX(dex);
    const SpeciesData* s = dex->species("Sneasler");
    ASSERT_NE(s, nullptr);
    EXPECT_EQ(s->base[0], 80);
    EXPECT_EQ(s->base[1], 130);
    EXPECT_EQ(s->base[5], 120);
    EXPECT_EQ(s->types, (std::vector<std::string>{"Fighting", "Poison"}));
    EXPECT_FALSE(s->nfe);
    EXPECT_TRUE(dex->species("Dragonair")->nfe);
}

TEST(SimDex, TypeEffectiveness){
    REQUIRE_DEX(dex);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Fire", {"Grass"}), 2.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Fire", {"Grass", "Bug"}), 4.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Fire", {"Water"}), 0.5);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Ground", {"Flying"}), 0.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Ground", {"Flying", "Fire"}), 0.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Normal", {"Ghost"}), 0.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Fighting", {"Normal", "Dark"}), 4.0);
    EXPECT_DOUBLE_EQ(dex->effectiveness("Water", {"Fire"}), 2.0);
}

TEST(SimDex, MegaFormes){
    REQUIRE_DEX(dex);
    const SpeciesData* chomp = dex->species("Garchomp");
    const SpeciesData* mega = dex->mega_forme(*chomp, "garchompite");
    ASSERT_NE(mega, nullptr);
    EXPECT_EQ(mega->name, "Garchomp-Mega");
    EXPECT_EQ(dex->mega_forme(*chomp, "leftovers"), nullptr);
    EXPECT_EQ(dex->mega_forme(*chomp, "salamencite"), nullptr);
    ASSERT_NE(dex->mega_forme(*dex->species("Charizard"), "charizarditey"), nullptr);
    EXPECT_EQ(dex->mega_forme(*dex->species("Charizard"), "charizarditey")->name, "Charizard-Mega-Y");
}

TEST(SimDex, NaturesAndMissingFile){
    REQUIRE_DEX(dex);
    const NatureData* adamant = dex->nature("Adamant");
    ASSERT_NE(adamant, nullptr);
    EXPECT_EQ(adamant->plus, 1);
    EXPECT_EQ(adamant->minus, 3);
    EXPECT_EQ(dex->nature("serious")->plus, -1);

    const auto missing = Dex::load("/nonexistent/dex.json");
    ASSERT_FALSE(missing);
    EXPECT_EQ(missing.error().code, ErrorCode::Io);
}
