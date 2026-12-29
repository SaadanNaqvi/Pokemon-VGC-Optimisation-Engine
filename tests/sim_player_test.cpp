#include "sim_support.hpp"

#include "sim/smart_player.hpp"

namespace{
    SidePokemon side_pokemon(const Dex& dex, const Build& b, bool active, double hp = 1.0){
        const Mon m = mon(dex, b);
        SidePokemon p;
        p.nickname = b.species;
        p.species = b.species;
        p.max_hp = m.stats[0];
        p.hp = static_cast<int>(p.max_hp * hp);
        p.fainted = p.hp <= 0;
        p.active = active;
        p.stats = m.stats;
        for (const auto& id : b.moves) p.moves.push_back(id);
        p.item = b.item;
        p.ability = b.ability;
        return p;
    }

    ActiveSlot slot_for(const Build& b, bool can_mega = false){
        ActiveSlot a;
        a.can_mega = can_mega;
        for (const auto& id : b.moves) a.moves.push_back({id, id == "protect" ? "self" : "normal", false});
        return a;
    }

    struct Scene{
        BuildTeam mine, theirs;
        std::unique_ptr<SmartPlayer> player;

        Scene(const Dex& dex, BuildTeam mine_in, BuildTeam theirs_in, std::vector<int> bring = {}, SmartFeatures features = {}) : mine(std::move(mine_in)), theirs(std::move(theirs_in)){
            auto created = SmartPlayer::create(dex, mine, theirs, std::move(bring), features);
            EXPECT_TRUE(created) << (created ? "" : created.error().message);
            if (created) player = std::move(*created);
        }

        void foe_arrives(const char* slot, const char* species, const char* hp = "100/100"){
            player->observe({std::string("|switch|p2") + slot + ": " + species + "|" + species + ", L50, M|" + hp});
        }
    };

    const Build kSneasler = build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"});
    const Build kRillaboom = build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"fakeout", "grassyglide", "highhorsepower", "woodhammer"});
    const Build kKingambit = build("Kingambit", "blackglasses", "defiant", "adamant", {"kowtowcleave", "protect", "suckerpunch", "swordsdance"});
    const Build kIncineroar = build("Incineroar", "sitrusberry", "intimidate", "careful", {"fakeout", "flareblitz", "partingshot", "taunt"});

    Request move_request(const Dex& dex, const std::vector<Build>& active, bool can_mega = false){
        Request r;
        r.side_id = "p1";
        for (const Build& b : active){
            r.pokemon.push_back(side_pokemon(dex, b, true));
            r.active.push_back(slot_for(b, can_mega));
        }
        return r;
    }
}

TEST(SimSmartPlayer, AttacksTheTargetItHitsHardest){
    REQUIRE_DEX(dex);
    SmartFeatures features;
    features.lookahead = false;
    Scene scene(*dex, {kSneasler, kRillaboom}, {kKingambit, kIncineroar}, {}, features);
    (void)scene.player->choose(move_request(*dex, {kSneasler, kRillaboom}));
    scene.foe_arrives("a", "Kingambit");
    scene.foe_arrives("b", "Incineroar");

    const std::string choice = scene.player->choose(move_request(*dex, {kSneasler, kRillaboom}));
    EXPECT_NE(choice.find("move 1 1"), std::string::npos) << choice;
}

TEST(SimSmartPlayer, FocusFiresInsteadOfOverkilling){
    REQUIRE_DEX(dex);
    SmartFeatures features;
    features.lookahead = false;
    Scene scene(*dex, {kSneasler, kRillaboom}, {kKingambit, kIncineroar}, {}, features);
    (void)scene.player->choose(move_request(*dex, {kSneasler, kRillaboom}));
    scene.foe_arrives("a", "Kingambit", "3/100");
    scene.foe_arrives("b", "Incineroar");

    const std::string choice = scene.player->choose(move_request(*dex, {kSneasler, kRillaboom}));
    const size_t comma = choice.find(", ");
    ASSERT_NE(comma, std::string::npos) << choice;
    const std::string first = choice.substr(0, comma), second = choice.substr(comma + 2);
    EXPECT_NE(first.back(), second.back()) << choice;
}

TEST(SimSmartPlayer, MegaEvolvesWhenAllowed){
    REQUIRE_DEX(dex);
    const Build salamence = build("Salamence", "salamencite", "intimidate", "modest", {"dracometeor", "hypervoice", "protect", "tailwind"});
    Scene scene(*dex, {salamence, kRillaboom}, {kKingambit, kIncineroar});
    (void)scene.player->choose(move_request(*dex, {salamence, kRillaboom}));
    scene.foe_arrives("a", "Kingambit");
    scene.foe_arrives("b", "Incineroar");

    Request request = move_request(*dex, {salamence, kRillaboom});
    request.active[0]->can_mega = true;
    const std::string choice = scene.player->choose(request);
    EXPECT_NE(choice.find(" mega"), std::string::npos) << choice;
    EXPECT_EQ(choice.find(" mega"), choice.rfind(" mega")) << choice;

    request.active[0]->can_mega = false;
    EXPECT_EQ(scene.player->choose(request).find(" mega"), std::string::npos);
}

TEST(SimSmartPlayer, SetsTailwindWhenSlowerAndNotWhenAlreadyUp){
    REQUIRE_DEX(dex);
    const Build slow = build("Pelipper", "sitrusberry", "drizzle", "bold", {"tailwind", "helpinghand"});
    const Build slow_ally = build("Indeedee-F", "rockyhelmet", "psychicsurge", "bold", {"followme", "helpinghand", "protect", "trickroom"});
    SmartFeatures features;
    features.lookahead = false; // neither of ours can attack, so there is nothing to look ahead to
    Scene scene(*dex, {slow, slow_ally}, {kSneasler, kIncineroar}, {}, features);
    (void)scene.player->choose(move_request(*dex, {slow, slow_ally}));
    scene.foe_arrives("a", "Sneasler");
    scene.foe_arrives("b", "Incineroar");

    const std::string first = scene.player->choose(move_request(*dex, {slow, slow_ally}));
    EXPECT_EQ(first.rfind("move 1", 0), 0u) << first;

    scene.player->observe({"|-sidestart|p1: A|move: Tailwind"});
    const std::string again = scene.player->choose(move_request(*dex, {slow, slow_ally}));
    EXPECT_EQ(again.rfind("move 2", 0), 0u) << again;
}

TEST(SimSmartPlayer, PreviewChoosesFourAndHonoursAFixedBring){
    REQUIRE_DEX(dex);
    const BuildTeam mine = {kSneasler, kRillaboom, kKingambit, kIncineroar,
        build("Salamence", "salamencite", "intimidate", "modest", {"dracometeor", "protect"}),
        build("Staraptor", "staraptite", "intimidate", "jolly", {"bravebird", "protect"})};
    Request preview;
    preview.team_preview = true;
    preview.side_id = "p1";
    for (const Build& b : mine) preview.pokemon.push_back(side_pokemon(*dex, b, false));

    Scene free_choice(*dex, mine, {kKingambit, kIncineroar});
    const std::string choice = free_choice.player->choose(preview);
    EXPECT_EQ(choice.rfind("team ", 0), 0u);
    EXPECT_EQ(choice.size(), 5u + 4u) << choice;

    Scene fixed(*dex, mine, {kKingambit, kIncineroar}, {5, 0, 2, 3});
    EXPECT_EQ(fixed.player->choose(preview), "team 6134");

    EXPECT_FALSE(SmartPlayer::create(*dex, mine, {kKingambit}, {9, 0, 1, 2}));
}

TEST(SimSmartPlayer, ForcedSwitchPicksTheBetterBenchPokemon){
    REQUIRE_DEX(dex);
    const Build ghost = build("Gengar", "leftovers", "cursedbody", "timid", {"shadowball", "protect"});
    Scene scene(*dex, {kSneasler, kRillaboom, kKingambit, ghost}, {kKingambit, kIncineroar});
    Request request;
    request.side_id = "p1";
    request.force_switch = {true, false};
    request.pokemon = {side_pokemon(*dex, kSneasler, true, 0.0), side_pokemon(*dex, kRillaboom, true),
        side_pokemon(*dex, kKingambit, false), side_pokemon(*dex, ghost, false)};
    (void)scene.player->choose(move_request(*dex, {kSneasler, kRillaboom}));
    scene.foe_arrives("a", "Kingambit");
    scene.foe_arrives("b", "Incineroar");

    const std::string choice = scene.player->choose(request);
    EXPECT_EQ(choice.rfind("switch ", 0), 0u) << choice;
    EXPECT_NE(choice.find(", pass"), std::string::npos) << choice;
}

namespace{
    const Build kGrassOnly = build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"grassyglide", "woodhammer"});
    const Build kWater = build("Basculegion", "lifeorb", "adaptability", "adamant", {"aquajet", "wavecrash", "protect", "lastrespects"});

    Request with_bench(const Dex& dex, const std::vector<Build>& active, const std::vector<Build>& bench){
        Request r = move_request(*&dex, active);
        for (const Build& b : bench) r.pokemon.push_back(side_pokemon(dex, b, false));
        return r;
    }

    // Our side has been seen at turn 1 and it is now `turn`; nothing of ours arrived recently
    void settle(Scene& scene, const Request& first, int turn){
        (void)scene.player->choose(first);
        scene.player->observe({"|turn|" + std::to_string(turn)});
    }
}

TEST(SimSmartPlayer, FakeOutOnlyWorksTheFirstTurnOut){
    REQUIRE_DEX(dex);
    const Build opener = build("Incineroar", "sitrusberry", "intimidate", "careful", {"fakeout", "protect"});
    const Build gentle = build("Sableye", "leftovers", "prankster", "calm", {"recover", "willowisp"});
    const Build slow = build("Farigiraf", "sitrusberry", "armortail", "sassy", {"helpinghand", "trickroom"});
    Scene scene(*dex, {opener, kRillaboom}, {gentle, slow});
    const Request request = move_request(*dex, {opener, kRillaboom});
    (void)scene.player->choose(request);
    scene.foe_arrives("a", "Sableye");
    scene.foe_arrives("b", "Farigiraf");
    EXPECT_EQ(scene.player->choose(request).rfind("move 1", 0), 0u) << "turn 1 should open with Fake Out";

    scene.player->observe({"|turn|6"});
    const std::string later = scene.player->choose(request);
    EXPECT_NE(later.rfind("move 1", 0), 0u) << later;
}

TEST(SimSmartPlayer, SwitchesOutOfABadMatchupToACounter){
    REQUIRE_DEX(dex);
    SmartFeatures features;
    features.lookahead = false;
    Scene scene(*dex, {kGrassOnly, kKingambit, kWater}, {kIncineroar, kKingambit}, {}, features);
    const Request request = with_bench(*dex, {kGrassOnly, kKingambit}, {kWater});
    settle(scene, request, 5);
    scene.foe_arrives("a", "Incineroar");

    const std::string choice = scene.player->choose(request);
    EXPECT_EQ(choice.rfind("switch 3", 0), 0u) << choice;
    EXPECT_NE(choice.find(", move"), std::string::npos) << "the other Pokemon keeps attacking: " << choice;
}

TEST(SimSmartPlayer, ClassicNeverSwitchesOnItsOwn){
    REQUIRE_DEX(dex);
    auto classic = SmartPlayer::create(*dex, {kGrassOnly, kKingambit, kWater}, {kIncineroar, kKingambit}, {}, SmartFeatures::classic());
    ASSERT_TRUE(classic);
    const Request request = with_bench(*dex, {kGrassOnly, kKingambit}, {kWater});
    (void)(*classic)->choose(request);
    (*classic)->observe({"|turn|5", "|switch|p2a: Incineroar|Incineroar, L50, M|100/100"});
    EXPECT_EQ((*classic)->choose(request).find("switch"), std::string::npos);
}

TEST(SimSmartPlayer, FeaturesParseFromText){
    const auto all = SmartFeatures::parse("");
    ASSERT_TRUE(all);
    EXPECT_TRUE(all->switching && all->fakeout && all->preview && all->speed && all->aware && all->lookahead && all->plan && all->adapt);
    EXPECT_FALSE(all->danger);

    const auto some = SmartFeatures::parse("noswitch,danger");
    ASSERT_TRUE(some);
    EXPECT_FALSE(some->switching);
    EXPECT_TRUE(some->danger);
    EXPECT_TRUE(some->fakeout);

    const auto none = SmartFeatures::parse("classic");
    ASSERT_TRUE(none);
    EXPECT_FALSE(none->switching || none->danger || none->fakeout || none->preview || none->speed || none->aware || none->lookahead || none->plan || none->adapt);

    EXPECT_FALSE(SmartFeatures::parse("noswitching"));
}

TEST(SimSmartPlayer, SwitchingCanBeTurnedOffOnItsOwn){
    REQUIRE_DEX(dex);
    const auto features = SmartFeatures::parse("noswitch");
    ASSERT_TRUE(features);
    auto player = SmartPlayer::create(*dex, {kGrassOnly, kKingambit, kWater}, {kIncineroar, kKingambit}, {}, *features);
    ASSERT_TRUE(player);
    const Request request = with_bench(*dex, {kGrassOnly, kKingambit}, {kWater});
    (void)(*player)->choose(request);
    (*player)->observe({"|turn|5", "|switch|p2a: Incineroar|Incineroar, L50, M|100/100"});
    EXPECT_EQ((*player)->choose(request).find("switch"), std::string::npos);
}

TEST(SimSmartPlayer, StaysInWhenItIsWinning){
    REQUIRE_DEX(dex);
    Scene scene(*dex, {kSneasler, kRillaboom, kWater}, {kKingambit, kIncineroar});
    const Request request = with_bench(*dex, {kSneasler, kRillaboom}, {kWater});
    settle(scene, request, 5);
    scene.foe_arrives("a", "Kingambit");
    scene.foe_arrives("b", "Incineroar");
    EXPECT_EQ(scene.player->choose(request).find("switch"), std::string::npos);
}

TEST(SimSmartPlayer, DoesNotSwitchRightAfterArriving){
    REQUIRE_DEX(dex);
    Scene scene(*dex, {kGrassOnly, kKingambit, kWater}, {kIncineroar, kKingambit});
    const Request request = with_bench(*dex, {kGrassOnly, kKingambit}, {kWater});
    (void)scene.player->choose(request);
    scene.player->observe({"|turn|4", "|switch|p1a: Rillaboom|Rillaboom, L50, M|100/100", "|turn|5"});
    scene.foe_arrives("a", "Incineroar");
    EXPECT_NE(scene.player->choose(request).rfind("switch", 0), 0u);
}

TEST(SimSmartPlayer, TrappedPokemonCannotSwitch){
    REQUIRE_DEX(dex);
    Scene scene(*dex, {kGrassOnly, kKingambit, kWater}, {kIncineroar, kKingambit});
    Request request = with_bench(*dex, {kGrassOnly, kKingambit}, {kWater});
    settle(scene, request, 5);
    scene.foe_arrives("a", "Incineroar");
    request.active[0]->trapped = true;
    EXPECT_NE(scene.player->choose(request).rfind("switch", 0), 0u);
}

TEST(SimSmartPlayer, ProtectsWhenAFasterFoeWillKnockItOutWithDangerLogicOn){
    REQUIRE_DEX(dex);
    const Build weak = build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"woodhammer", "protect"});
    SmartFeatures features;
    features.danger = true;
    Scene scene(*dex, {weak, kKingambit}, {kSneasler, kIncineroar}, {}, features);
    Request request = move_request(*dex, {weak, kKingambit});
    request.pokemon[0] = side_pokemon(*dex, weak, true, 0.15);
    settle(scene, request, 5);
    scene.foe_arrives("a", "Sneasler");
    scene.foe_arrives("b", "Incineroar");

    const std::string choice = scene.player->choose(request);
    EXPECT_EQ(choice.rfind("move 2", 0), 0u) << choice;
}

TEST(SimSmartPlayer, PreviewBringsTheAnswersToTheirTeam){
    REQUIRE_DEX(dex);
    const Build staraptor = build("Staraptor", "staraptite", "intimidate", "jolly", {"bravebird", "protect"});
    const BuildTeam mine = {kRillaboom, kSneasler, kWater, kIncineroar, staraptor,
        build("Pelipper", "sitrusberry", "drizzle", "bold", {"hurricane", "protect"})};
    Request preview;
    preview.team_preview = true;
    preview.side_id = "p1";
    for (const Build& b : mine) preview.pokemon.push_back(side_pokemon(*dex, b, false));

    Scene scene(*dex, mine, {kKingambit, kIncineroar, kRillaboom});
    const std::string choice = scene.player->choose(preview);
    ASSERT_EQ(choice.size(), 9u) << choice;
    EXPECT_NE(choice.find('2'), std::string::npos) << "Sneasler hits Kingambit four times over: " << choice;
    EXPECT_NE(choice.find('3'), std::string::npos) << "Basculegion answers Incineroar: " << choice;
}

TEST(SimSmartPlayer, IntimidateBackfiresOnTheRightAbilities){
    REQUIRE_DEX(dex);
    Mon plain = mon(*dex, kRillaboom);
    apply_intimidate(plain);
    EXPECT_EQ(plain.boosts[1], -1);

    Mon defiant = mon(*dex, kKingambit);
    apply_intimidate(defiant);
    EXPECT_EQ(defiant.boosts[1], 1);

    Mon contrary = mon(*dex, kRillaboom);
    contrary.ability = "contrary";
    apply_intimidate(contrary);
    EXPECT_EQ(contrary.boosts[1], 1);
}

TEST(SimSmartPlayer, SearchTakesBothKnockoutsWhenBothAreThere){
    REQUIRE_DEX(dex);
    const Build water = build("Basculegion", "lifeorb", "adaptability", "adamant", {"aquajet", "wavecrash"});
    const Build grass = build("Rillaboom", "assaultvest", "grassysurge", "adamant", {"grassyglide", "woodhammer"});
    Scene scene(*dex, {water, grass}, {kKingambit, kIncineroar});
    (void)scene.player->choose(move_request(*dex, {water, grass}));
    scene.foe_arrives("a", "Kingambit", "3/100");
    scene.foe_arrives("b", "Incineroar", "3/100");

    const std::string choice = scene.player->choose(move_request(*dex, {water, grass}));
    const size_t comma = choice.find(", ");
    ASSERT_NE(comma, std::string::npos) << choice;
    EXPECT_NE(choice.substr(0, comma).back(), choice.back()) << choice;
}

TEST(SimSmartPlayer, NextGameOfASeriesStartsFreshAndLeadsIntoTheirLastLeads){
    REQUIRE_DEX(dex);
    const BuildTeam mine = {kRillaboom, kSneasler, kWater, kIncineroar};
    const BuildTeam theirs = {kKingambit, kIncineroar, kRillaboom, kWater};
    Request preview;
    preview.team_preview = true;
    preview.side_id = "p1";
    for (const Build& b : mine) preview.pokemon.push_back(side_pokemon(*dex, b, false));
    Scene scene(*dex, mine, theirs);
    (void)scene.player->choose(preview);
    scene.foe_arrives("a", "Kingambit");
    scene.player->observe({"|turn|1", "|faint|p2a: Kingambit"});

    scene.player->new_game();
    const std::string choice = scene.player->choose(preview);
    ASSERT_EQ(choice.size(), 9u) << choice;
    EXPECT_NE(choice.substr(5, 2).find('2'), std::string::npos) << "Sneasler leads into the Kingambit they led: " << choice;
}

TEST(SimRandomPlayer, MakesWellFormedChoices){
    REQUIRE_DEX(dex);
    RandomPlayer random(7);
    Request preview;
    preview.team_preview = true;
    for (int i = 0; i < 6; i++) preview.pokemon.push_back(side_pokemon(*dex, kSneasler, false));
    const std::string team = random.choose(preview);
    EXPECT_EQ(team.rfind("team ", 0), 0u);
    EXPECT_EQ(team.size(), 9u);

    for (int i = 0; i < 20; i++){
        const std::string choice = random.choose(move_request(*dex, {kSneasler, kRillaboom}));
        EXPECT_EQ(choice.rfind("move ", 0), 0u) << choice;
        EXPECT_NE(choice.find(", move "), std::string::npos) << choice;
        EXPECT_EQ(choice.find("mega"), std::string::npos);
    }
}
