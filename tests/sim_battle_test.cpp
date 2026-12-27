#include <filesystem>
#include <fstream>

#include "sim/battle.hpp"
#include "sim/engine_process.hpp"
#include "sim/smart_player.hpp"
#include "sim_support.hpp"

namespace{
    bool engine_installed(){
        return std::filesystem::exists(std::string(VGC_ENGINE_DIR) + "/dist/sim/battle-stream.js");
    }

    BuildTeam team_file(const char* name){
        std::ifstream in(std::string(VGC_TEAM_DIR) + "/" + name);
        return ojson::parse(in).get<BuildTeam>();
    }

    BattleOptions options(int seed){
        BattleOptions o;
        o.showdown_dir = VGC_ENGINE_DIR;
        o.seed = seed;
        return o;
    }
}

#define REQUIRE_ENGINE() if (!engine_installed()) GTEST_SKIP() << "Showdown is not installed (run `npm run setup` in sim/)"

TEST(SimBattle, RandomPlayersFinishABattle){
    REQUIRE_DEX(dex);
    REQUIRE_ENGINE();
    const BuildTeam a = team_file("example_a.json"), b = team_file("example_b.json");
    const auto packed_a = pack_team(*dex, a), packed_b = pack_team(*dex, b);
    ASSERT_TRUE(packed_a);
    ASSERT_TRUE(packed_b);

    RandomPlayer pa(1), pb(2);
    const auto result = run_battle(*packed_a, *packed_b, pa, pb, options(3));
    ASSERT_TRUE(result) << result.error().message;
    EXPECT_FALSE(result->timed_out);
    EXPECT_GE(result->winner, -1);
    EXPECT_GT(result->turns, 0);
    EXPECT_EQ(result->invalid_choices, 0);
}

TEST(SimBattle, TheSameSeedPlaysTheSameBattle){
    REQUIRE_DEX(dex);
    REQUIRE_ENGINE();
    const BuildTeam a = team_file("example_a.json"), b = team_file("example_b.json");
    const auto packed_a = pack_team(*dex, a), packed_b = pack_team(*dex, b);
    ASSERT_TRUE(packed_a);

    BattleResult results[2];
    for (BattleResult& r : results){
        RandomPlayer pa(11), pb(12);
        BattleOptions o = options(5);
        o.keep_log = true;
        auto played = run_battle(*packed_a, *packed_b, pa, pb, o);
        ASSERT_TRUE(played) << played.error().message;
        r = std::move(*played);
    }
    EXPECT_EQ(results[0].winner, results[1].winner);
    EXPECT_EQ(results[0].turns, results[1].turns);
    for (BattleResult& r : results){
        std::erase_if(r.log, [](const std::string& line){ return line.rfind("|t:|", 0) == 0; });
    }
    EXPECT_EQ(results[0].log, results[1].log);
}

TEST(SimBattle, ATurnLimitEndsALongBattle){
    REQUIRE_DEX(dex);
    REQUIRE_ENGINE();
    const BuildTeam a = team_file("example_a.json");
    const auto packed = pack_team(*dex, a);
    ASSERT_TRUE(packed);
    RandomPlayer pa(1), pb(2);
    BattleOptions o = options(1);
    o.max_turns = 1;
    const auto result = run_battle(*packed, *packed, pa, pb, o);
    ASSERT_TRUE(result) << result.error().message;
    EXPECT_TRUE(result->timed_out);
}

TEST(SimBattle, TheSmartPlayerBeatsRandomInAMirrorMatch){
    REQUIRE_DEX(dex);
    REQUIRE_ENGINE();
    const BuildTeam team = team_file("example_a.json");
    const auto packed = pack_team(*dex, team);
    ASSERT_TRUE(packed);

    int smart_wins = 0, decided = 0;
    for (int game = 0; game < 30; game++){
        auto smart = SmartPlayer::create(*dex, team, team);
        ASSERT_TRUE(smart);
        RandomPlayer random(static_cast<std::uint64_t>(game));
        const bool smart_first = game % 2 == 0;
        const auto result = smart_first ? run_battle(*packed, *packed, **smart, random, options(game)) : run_battle(*packed, *packed, random, **smart, options(game));
        ASSERT_TRUE(result) << result.error().message;
        EXPECT_EQ(result->invalid_choices, 0);
        if (result->winner < 0) continue;
        decided++;
        if ((result->winner == 0) == smart_first) smart_wins++;
    }
    ASSERT_GT(decided, 25);
    EXPECT_GE(smart_wins, decided * 3 / 4) << smart_wins << " of " << decided;
}

TEST(SimBattle, ValidatesTeams){
    REQUIRE_DEX(dex);
    REQUIRE_ENGINE();
    const BuildTeam team = team_file("example_a.json");
    const auto packed = pack_team(*dex, team);
    ASSERT_TRUE(packed);
    EXPECT_TRUE(validate_team(VGC_ENGINE_DIR, "gen9championsvgc2026regmd", *packed));

    BuildTeam clash = team;
    clash[1].item = clash[0].item;
    const auto bad = pack_team(*dex, clash);
    ASSERT_TRUE(bad);
    const auto verdict = validate_team(VGC_ENGINE_DIR, "gen9championsvgc2026regmd", *bad);
    ASSERT_FALSE(verdict);
    EXPECT_EQ(verdict.error().code, ErrorCode::Format);
}

TEST(SimBattle, MissingEngineIsAnError){
    auto engine = EngineProcess::start("/nonexistent/showdown");
    if (!engine) return;
    EngineProcess e = std::move(*engine);
    ASSERT_TRUE(e.send(">start {}"));
    const auto message = e.read_message();
    EXPECT_TRUE(!message || !*message);
}
