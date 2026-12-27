#include "sim/bring_plan.hpp"
#include "sim/paste.hpp"
#include "sim_support.hpp"

namespace{
    const char* kPaste =
        "Heatran (F) @ Heatranite \\nAbility: Flash Fire\\nModest Nature\\nLevel: 50\\n- Heat Wave\\n- Protect\\n- Flash Cannon\\n- Power Gem\\n";

    std::string paste_of(std::initializer_list<const char*> blocks){
        std::string text;
        for (const char* b : blocks){
            std::string block = b;
            for (size_t at = block.find("\\n"); at != std::string::npos; at = block.find("\\n", at + 1)) block.replace(at, 2, "\n");
            text += block + "\n\n";
        }
        return text;
    }
}

TEST(Paste, ReadsTheShowdownExportFormat){
    REQUIRE_DEX(dex);
    const auto team = parse_paste(*dex, paste_of({kPaste, "Rillaboom (M) @ Assault Vest\\nAbility: Grassy Surge\\nAdamant Nature\\n- Wood Hammer\\n- Fake Out"}));
    ASSERT_TRUE(team) << team.error().message;
    ASSERT_EQ(team->size(), 2u);
    EXPECT_EQ((*team)[0].species, "Heatran");
    EXPECT_EQ((*team)[0].item, "heatranite");
    EXPECT_EQ((*team)[0].ability, "flashfire");
    EXPECT_EQ((*team)[0].nature, "modest");
    EXPECT_EQ((*team)[0].moves, (std::vector<std::string>{"heatwave", "protect", "flashcannon", "powergem"}));
    EXPECT_EQ((*team)[1].species, "Rillaboom");
    EXPECT_EQ((*team)[1].item, "assaultvest");
    EXPECT_EQ((*team)[1].moves.size(), 2u);
}

TEST(Paste, NicknamesAndGendersAreIgnored){
    REQUIRE_DEX(dex);
    const auto team = parse_paste(*dex, paste_of({"Bonk (Annihilape) (F) @ Focus Sash\\nAbility: Defiant\\nAdamant Nature\\nEVs: 32 Atk\\n- Protect\\n- Rage Fist"}));
    ASSERT_TRUE(team) << team.error().message;
    EXPECT_EQ((*team)[0].species, "Annihilape");
    EXPECT_EQ((*team)[0].item, "focussash");
}

TEST(Paste, FormeNamesMatchTheDex){
    REQUIRE_DEX(dex);
    const auto team = parse_paste(*dex, paste_of({"Floette-Eternal (F) @ Floettite\\nAbility: Flower Veil\\nModest Nature\\n- Moonblast\\n- Protect",
                                                   "Slowking-Galar (F) @ Sitrus Berry\\nAbility: Regenerator\\nRelaxed Nature\\n- Trick Room\\n- Psychic"}));
    ASSERT_TRUE(team) << team.error().message;
    EXPECT_EQ((*team)[0].species, "Floette-Eternal");
    EXPECT_EQ((*team)[1].species, "Slowking-Galar");
}

TEST(Paste, RejectsUnknownPokemonMovesAndEmptyText){
    REQUIRE_DEX(dex);
    EXPECT_FALSE(parse_paste(*dex, paste_of({"Fakemon @ Leftovers\\nAbility: Pressure\\n- Protect"})));
    EXPECT_FALSE(parse_paste(*dex, paste_of({"Heatran @ Leftovers\\nAbility: Flash Fire\\n- Not A Move"})));
    EXPECT_FALSE(parse_paste(*dex, "  \n\n"));
    EXPECT_FALSE(parse_paste(*dex, paste_of({"Heatran @ Leftovers\\n"})));
}

TEST(Paste, MoreThanSixIsAnError){
    REQUIRE_DEX(dex);
    std::string text;
    for (int i = 0; i < 7; i++) text += "Heatran @ Leftovers\nAbility: Flash Fire\n- Protect\n\n";
    EXPECT_FALSE(parse_paste(*dex, text));
}

TEST(BringPlan, RanksEveryFourBestFirstWithLeadsFirst){
    REQUIRE_DEX(dex);
    const BuildTeam mine = {
        build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"}),
        build("Basculegion", "lifeorb", "adaptability", "adamant", {"aquajet", "wavecrash", "protect", "lastrespects"}),
        build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"fakeout", "grassyglide", "highhorsepower", "woodhammer"}),
        build("Pelipper", "sitrusberry", "drizzle", "bold", {"hurricane", "protect"}),
        build("Staraptor", "staraptite", "intimidate", "jolly", {"bravebird", "protect"}),
        build("Gengar", "leftovers", "cursedbody", "timid", {"shadowball", "protect"})};
    const BuildTeam theirs = {
        build("Kingambit", "blackglasses", "defiant", "adamant", {"kowtowcleave", "protect", "suckerpunch"}),
        build("Incineroar", "sitrusberry", "intimidate", "careful", {"fakeout", "flareblitz", "partingshot", "taunt"})};

    const BringPlan plan = rank_brings(*dex, mine, theirs);
    ASSERT_EQ(plan.options.size(), 15u);
    ASSERT_EQ(plan.advantage.size(), 6u);
    for (size_t k = 1; k < plan.options.size(); k++) EXPECT_GE(plan.options[k - 1].score, plan.options[k].score);
    for (const BringOption& option : plan.options){
        EXPECT_EQ(option.order.size(), 4u);
        EXPECT_EQ(std::set<int>(option.order.begin(), option.order.end()).size(), 4u);
    }
    const auto& best = plan.options.front().order;
    EXPECT_NE(std::find(best.begin(), best.end(), 0), best.end()) << "Sneasler hits Kingambit four times over";
    EXPECT_GT(plan.advantage[0][0], 0.3);
}
