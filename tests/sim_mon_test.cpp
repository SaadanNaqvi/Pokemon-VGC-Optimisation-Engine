#include "sim_support.hpp"

namespace{
    int sum(const Stats& s){
        int total = 0;
        for (int v : s) total += v;
        return total;
    }
}

TEST(SimSpread, ChampionStatsMatchTheEngine){
    REQUIRE_DEX(dex);
    const Mon sneasler = mon(*dex, build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"}));
    EXPECT_EQ(sneasler.stats, (Stats{157, 200, 80, 54, 100, 172}));
    const Mon chandelure = mon(*dex, build("Chandelure", "chandelurite", "flashfire", "modest", {"heatwave", "overheat", "protect", "shadowball"}));
    EXPECT_EQ(chandelure.stats, (Stats{137, 67, 110, 216, 110, 132}));
}

TEST(SimSpread, OffensiveBuildMaxesAttackAndSpeed){
    REQUIRE_DEX(dex);
    const auto s = optimal_spread(*dex, build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"}));
    ASSERT_TRUE(s);
    EXPECT_EQ(*s, (Stats{2, 32, 0, 0, 0, 32}));
}

TEST(SimSpread, SpecialAttackerUsesSpecialAttack){
    REQUIRE_DEX(dex);
    const auto s = optimal_spread(*dex, build("Chandelure", "chandelurite", "flashfire", "modest", {"heatwave", "overheat", "protect", "shadowball"}));
    ASSERT_TRUE(s);
    EXPECT_EQ((*s)[3], 32);
    EXPECT_EQ((*s)[1], 0);
    EXPECT_EQ((*s)[5], 32);
}

TEST(SimSpread, TrickRoomOrSpeedLoweringNatureGetsNoSpeed){
    REQUIRE_DEX(dex);
    const auto tr = optimal_spread(*dex, build("Indeedee-F", "rockyhelmet", "psychicsurge", "bold", {"followme", "helpinghand", "protect", "trickroom"}));
    ASSERT_TRUE(tr);
    EXPECT_EQ((*tr)[5], 0);
    const auto brave = optimal_spread(*dex, build("Kingambit", "blackglasses", "defiant", "brave", {"kowtowcleave", "suckerpunch", "swordsdance", "protect"}));
    ASSERT_TRUE(brave);
    EXPECT_EQ((*brave)[5], 0);
    EXPECT_EQ((*brave)[1], 32);
}

TEST(SimSpread, BulkyNatureMaxesHpAndItsDefence){
    REQUIRE_DEX(dex);
    const auto s = optimal_spread(*dex, build("Incineroar", "sitrusberry", "intimidate", "careful", {"fakeout", "flareblitz", "partingshot", "taunt"}));
    ASSERT_TRUE(s);
    EXPECT_EQ((*s)[0], 32);
    EXPECT_EQ((*s)[4], 32);
}

TEST(SimSpread, BodyPressInvestsInDefence){
    REQUIRE_DEX(dex);
    const auto s = optimal_spread(*dex, build("Archaludon", "leftovers", "stamina", "bold", {"bodypress", "ironhead", "protect", "dracometeor"}));
    ASSERT_TRUE(s);
    EXPECT_EQ((*s)[2], 32);
}

TEST(SimSpread, EveryBuildUsesAll66PointsWithinTheCap){
    REQUIRE_DEX(dex);
    const char* natures[] = {"adamant", "modest", "jolly", "timid", "bold", "calm", "careful", "impish", "brave", "quiet", "relaxed", "sassy", "serious"};
    const char* species[] = {"Sneasler", "Kingambit", "Pelipper", "Archaludon", "Indeedee-F", "Dragonite", "Ceruledge", "Gardevoir"};
    const std::vector<std::vector<std::string>> move_sets = {{"closecombat"}, {"hurricane"}, {"bodypress", "ironhead"}, {"protect"}, {"trickroom", "psychic"}};
    for (const char* sp : species){
        for (const char* nature : natures){
            for (const auto& moves : move_sets){
                const auto s = optimal_spread(*dex, build(sp, "leftovers", "", nature, moves));
                ASSERT_TRUE(s) << sp << " " << nature;
                EXPECT_EQ(sum(*s), 66) << sp << " " << nature;
                for (int v : *s){
                    EXPECT_GE(v, 0);
                    EXPECT_LE(v, 32);
                }
                const NatureData* n = dex->nature(nature);
                if (n->minus >= 0) EXPECT_EQ((*s)[static_cast<size_t>(n->minus)], 0) << sp << " " << nature;
            }
        }
    }
}

TEST(SimSpread, UnknownNamesAreErrors){
    REQUIRE_DEX(dex);
    EXPECT_FALSE(optimal_spread(*dex, build("Nopemon", "", "", "adamant", {})));
    EXPECT_FALSE(optimal_spread(*dex, build("Sneasler", "", "", "nopenature", {})));
    EXPECT_FALSE(make_mon(*dex, build("Nopemon", "", "", "adamant", {})));
}

TEST(SimMon, MegaEvolveChangesFormeStatsAndAbility){
    REQUIRE_DEX(dex);
    Mon m = mon(*dex, build("Salamence", "salamencite", "intimidate", "modest", {"dracometeor", "hypervoice", "protect", "tailwind"}));
    const int before = m.stats[3];
    EXPECT_TRUE(mega_evolve(*dex, m));
    EXPECT_TRUE(m.megaed);
    EXPECT_EQ(m.species->name, "Salamence-Mega");
    EXPECT_EQ(m.ability, "aerilate");
    EXPECT_GT(m.stats[1], 0);
    EXPECT_NE(m.stats[3], before);
    EXPECT_FALSE(mega_evolve(*dex, m));

    Mon plain = mon(*dex, build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat"}));
    EXPECT_FALSE(mega_evolve(*dex, plain));
    EXPECT_FALSE(plain.megaed);
}
