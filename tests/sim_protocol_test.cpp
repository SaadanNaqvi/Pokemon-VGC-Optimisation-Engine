#include "sim_support.hpp"

#include "sim/protocol.hpp"

namespace{
    const char* const kMoveRequest = R"({
        "active":[{"moves":[{"move":"Close Combat","id":"closecombat","target":"normal","disabled":false},
                            {"move":"Protect","id":"protect","target":"self","disabled":true}],"canMegaEvo":true},
                  {"moves":[{"move":"Electro Shot","id":"electroshot"}],"trapped":true}],
        "side":{"name":"A","id":"p1","pokemon":[
            {"ident":"p1: Sneasler","details":"Sneasler, L50, F","condition":"88/157 brn","active":true,
             "stats":{"atk":200,"def":80,"spa":54,"spd":100,"spe":172},"moves":["closecombat","protect"],"item":"whiteherb","ability":"unburden"},
            {"ident":"p1: Kingambit","details":"Kingambit, L50, M","condition":"0 fnt","active":true,
             "stats":{"atk":205,"def":140,"spa":72,"spd":105,"spe":102},"moves":["suckerpunch"],"item":"blackglasses","ability":"defiant"}]}})";
}

TEST(SimProtocol, ParsesAMoveRequest){
    const auto request = parse_request(ojson::parse(kMoveRequest));
    ASSERT_TRUE(request) << request.error().message;
    EXPECT_EQ(request->side_id, "p1");
    EXPECT_FALSE(request->wait);
    EXPECT_FALSE(request->team_preview);
    EXPECT_FALSE(request->needs_switch());

    ASSERT_EQ(request->active.size(), 2u);
    ASSERT_TRUE(request->active[0]);
    EXPECT_TRUE(request->active[0]->can_mega);
    EXPECT_EQ(request->active[0]->moves[0].target, "normal");
    EXPECT_TRUE(request->active[0]->moves[1].disabled);
    EXPECT_TRUE(request->active[1]->trapped);
    EXPECT_EQ(request->active[1]->moves[0].target, "");

    ASSERT_EQ(request->pokemon.size(), 2u);
    const SidePokemon& sneasler = request->pokemon[0];
    EXPECT_EQ(sneasler.nickname, "Sneasler");
    EXPECT_EQ(sneasler.species, "Sneasler");
    EXPECT_EQ(sneasler.hp, 88);
    EXPECT_EQ(sneasler.max_hp, 157);
    EXPECT_EQ(sneasler.status, "brn");
    EXPECT_NEAR(sneasler.hp_fraction(), 88.0 / 157.0, 1e-9);
    EXPECT_EQ(sneasler.stats[1], 200);
    EXPECT_TRUE(request->pokemon[1].fainted);
    EXPECT_EQ(request->pokemon[1].hp, 0);
    EXPECT_EQ(request->pokemon[1].status, "");
}

TEST(SimProtocol, ParsesPreviewWaitAndForcedSwitches){
    const auto preview = parse_request(ojson::parse(R"({"teamPreview":true,"side":{"id":"p2","pokemon":[]}})"));
    ASSERT_TRUE(preview);
    EXPECT_TRUE(preview->team_preview);

    const auto wait = parse_request(ojson::parse(R"({"wait":true,"side":{"id":"p1","pokemon":[]}})"));
    ASSERT_TRUE(wait);
    EXPECT_TRUE(wait->wait);

    const auto forced = parse_request(ojson::parse(R"({"forceSwitch":[true,false],"side":{"id":"p1","pokemon":[]}})"));
    ASSERT_TRUE(forced);
    EXPECT_TRUE(forced->needs_switch());
    EXPECT_EQ(forced->force_switch, (std::vector<bool>{true, false}));
}

TEST(SimProtocol, MalformedRequestsAreErrors){
    EXPECT_FALSE(parse_request(ojson::parse(R"({"side":{"id":"p1","pokemon":[{"ident":"p1: A","details":"A","condition":"x/y"}]}})")));
    EXPECT_FALSE(parse_request(ojson::parse(R"({"forceSwitch":"yes"})")));
}

TEST(SimProtocol, PacksTeamsInShowdownFormat){
    REQUIRE_DEX(dex);
    const BuildTeam team = {
        build("Sneasler", "whiteherb", "unburden", "adamant", {"closecombat", "fakeout", "gunkshot", "protect"}),
        build("Indeedee-F", "rockyhelmet", "psychicsurge", "bold", {"followme", "trickroom"}),
    };
    const auto packed = pack_team(*dex, team);
    ASSERT_TRUE(packed) << packed.error().message;
    EXPECT_EQ(*packed,
        "Sneasler||whiteherb|unburden|closecombat,fakeout,gunkshot,protect|adamant|2,32,0,0,0,32||||50|"
        "]Indeedee-F||rockyhelmet|psychicsurge|followme,trickroom|bold|32,0,32,2,0,0||||50|");

    EXPECT_FALSE(pack_team(*dex, {build("Nopemon", "", "", "adamant", {})}));
}
