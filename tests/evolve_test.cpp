#include <filesystem>
#include <fstream>
#include <set>

#include "common/battle_loader.hpp"
#include "sim/evolve.hpp"
#include "sim/match.hpp"
#include "sim/protocol.hpp"
#include "sim/team_pool.hpp"
#include "sim_support.hpp"

namespace{
    bool engine_installed(){
        return std::filesystem::exists(std::string(VGC_ENGINE_DIR) + "/dist/sim/battle-stream.js");
    }

    std::string roster_path(){
        return std::string(VGC_FIXTURE_DIR) + "/../../data/regulation_mons.json";
    }

    BuildTeam team_file(const char* name){
        std::ifstream in(std::string(VGC_TEAM_DIR) + "/" + name);
        return ojson::parse(in).get<BuildTeam>();
    }

    // Every species of the example teams, with its builds taken from those teams plus extra moves.
    struct Data{
        UsageTable usage;
        SetTable sets;

        Data(){
            for (const char* file : {"example_a.json", "example_b.json"}){
                for (const Build& b : team_file(file)){
                    UsageStats u;
                    u.used = 500;
                    usage[b.species] = u;
                    SetStats& s = sets[b.species];
                    s.sheets += 20;
                    s.items[b.item] += 20;
                    s.abilities[b.ability] += 20;
                    s.natures[b.nature] += 20;
                    for (const std::string& m : b.moves) s.moves[m] += 20;
                    s.moves["protect"] += 20;
                    s.moves["facade"] += 10;
                    s.moves["swordsdance"] += 10;
                    s.items["sitrusberry"] += 10;
                    s.natures["jolly"] += 10;
                    s.natures["modest"] += 10;
                    std::vector<std::string> moves = b.moves;
                    std::sort(moves.begin(), moves.end());
                    std::string key = b.item + "|" + b.ability + "|" + b.nature + "|";
                    for (size_t i = 0; i < moves.size(); i++) key += (i ? "+" : "") + moves[i];
                    s.builds[key].sheets = 20;
                }
            }
        }
    };
}

TEST(TeamPool, KeyAndLegalityIgnoreOrder){
    REQUIRE_DEX(dex);
    BuildTeam a = team_file("example_a.json");
    BuildTeam b = a;
    std::reverse(b.begin(), b.end());
    EXPECT_EQ(team_key(a), team_key(b));
    EXPECT_TRUE(legal_team(*dex, a));
}

TEST(TeamPool, RejectsRepeatedItemsSpeciesAndMoves){
    REQUIRE_DEX(dex);
    BuildTeam item = team_file("example_a.json");
    item[1].item = item[0].item;
    EXPECT_FALSE(legal_team(*dex, item));

    BuildTeam species = team_file("example_a.json");
    species[1] = species[0];
    species[1].item = "leftovers";
    EXPECT_FALSE(legal_team(*dex, species));

    BuildTeam moves = team_file("example_a.json");
    moves[0].moves[1] = moves[0].moves[0];
    EXPECT_FALSE(legal_team(*dex, moves));
}

TEST(TeamPool, RosterLeavesOutMegasAndRejectsOtherSpecies){
    REQUIRE_DEX(dex);
    const auto roster = load_roster(roster_path());
    ASSERT_TRUE(roster) << roster.error().message;
    EXPECT_TRUE(roster->contains("sneasler"));
    EXPECT_FALSE(roster->contains("venusaurmega"));

    const BuildTeam team = team_file("example_a.json");
    EXPECT_TRUE(legal_team(*dex, team, &*roster));
    std::set<std::string> small{"basculegion"};
    EXPECT_FALSE(legal_team(*dex, team, &small));
}

TEST(TeamPool, PoolOnlyHoldsAllowedSpecies){
    REQUIRE_DEX(dex);
    const Data data;
    const std::set<std::string> allowed{"basculegion", "golisopod", "archaludon", "chandelure", "pelipper", "indeedeef", "sneasler"};
    const BuildPool pool = BuildPool::create(*dex, data.usage, data.sets, 100, 5, allowed);
    EXPECT_EQ(pool.size(), 7u);

    std::mt19937_64 rng(4);
    for (int i = 0; i < 20; i++){
        const auto team = pool.random_team(rng, 0.5, 6);
        ASSERT_TRUE(team);
        for (const Build& b : *team) EXPECT_TRUE(allowed.contains(to_id(b.species))) << b.species;
    }
}

TEST(TeamPool, BuildFromKeyRoundTrips){
    const auto build = build_from_key("Sneasler", "whiteherb|unburden|adamant|closecombat+fakeout+gunkshot+protect");
    ASSERT_TRUE(build);
    EXPECT_EQ(build->item, "whiteherb");
    EXPECT_EQ(build->nature, "adamant");
    EXPECT_EQ(build->moves.size(), 4u);
    EXPECT_FALSE(build_from_key("Sneasler", "whiteherb|unburden"));
}

TEST(TeamPool, RandomTeamsAreLegalAndVaried){
    REQUIRE_DEX(dex);
    const Data data;
    const BuildPool pool = BuildPool::create(*dex, data.usage, data.sets, 100, 5);
    ASSERT_EQ(pool.size(), 12u);

    std::mt19937_64 rng(1);
    std::set<std::string> keys;
    for (int i = 0; i < 30; i++){
        const auto team = pool.random_team(rng, 0.3);
        ASSERT_TRUE(team);
        EXPECT_EQ(team->size(), 6u);
        EXPECT_TRUE(legal_team(*dex, *team));
        keys.insert(team_key(*team));
    }
    EXPECT_GT(keys.size(), 10u);
}

TEST(TeamPool, MutationsStayLegalAndChangeTheTeam){
    REQUIRE_DEX(dex);
    const Data data;
    const BuildPool pool = BuildPool::create(*dex, data.usage, data.sets, 100, 5);
    std::mt19937_64 rng(2);
    const BuildTeam start = team_file("example_a.json");

    int changed = 0, produced = 0;
    for (int i = 0; i < 100; i++){
        const auto child = pool.mutate(start, rng, 0.25);
        if (!child) continue;
        produced++;
        EXPECT_TRUE(legal_team(*dex, *child));
        if (team_key(*child) != team_key(start)) changed++;
    }
    EXPECT_GT(produced, 50);
    EXPECT_GT(changed, 45);
}

TEST(TeamPool, CrossoverMixesTwoParents){
    REQUIRE_DEX(dex);
    const Data data;
    const BuildPool pool = BuildPool::create(*dex, data.usage, data.sets, 100, 5);
    std::mt19937_64 rng(3);
    const BuildTeam a = team_file("example_a.json"), b = team_file("example_b.json");

    int mixed = 0;
    for (int i = 0; i < 40; i++){
        const auto child = pool.crossover(a, b, rng);
        if (!child) continue;
        EXPECT_TRUE(legal_team(*dex, *child));
        std::set<std::string> from_a, from_b;
        for (const Build& m : team_file("example_a.json")) from_a.insert(m.species);
        for (const Build& m : team_file("example_b.json")) from_b.insert(m.species);
        bool has_a = false, has_b = false;
        for (const Build& m : *child){
            has_a = has_a || from_a.contains(m.species);
            has_b = has_b || from_b.contains(m.species);
        }
        if (has_a && has_b) mixed++;
    }
    EXPECT_GT(mixed, 20);
}

TEST(Match, CountsEveryGameAndBothSeats){
    REQUIRE_DEX(dex);
    if (!engine_installed()) GTEST_SKIP() << "Showdown is not installed";
    const BuildTeam a = team_file("example_a.json"), b = team_file("example_b.json");
    const auto packed_a = pack_team(*dex, a), packed_b = pack_team(*dex, b);
    ASSERT_TRUE(packed_a);
    ASSERT_TRUE(packed_b);

    MatchSpec spec;
    spec.a = Seat{&a, &*packed_a, PlayerKind::Smart, "", {}};
    spec.b = Seat{&b, &*packed_b, PlayerKind::Random, "", {}};
    spec.games = 6;
    spec.seed = 5;
    MatchOptions options;
    options.showdown_dir = VGC_ENGINE_DIR;
    options.threads = 3;

    const std::vector<MatchResult> results = play_matches(*dex, {spec, spec}, options);
    ASSERT_EQ(results.size(), 2u);
    for (const MatchResult& r : results){
        ASSERT_FALSE(r.error) << r.error->message;
        EXPECT_EQ(r.games(), 6);
        EXPECT_EQ(r.invalid, 0);
    }
    EXPECT_EQ(results[0].wins_a, results[1].wins_a);
}

TEST(Match, ABrokenTeamFailsOnlyItsOwnSpec){
    REQUIRE_DEX(dex);
    if (!engine_installed()) GTEST_SKIP() << "Showdown is not installed";
    const BuildTeam a = team_file("example_a.json"), b = team_file("example_b.json");
    const auto packed_a = pack_team(*dex, a), packed_b = pack_team(*dex, b);
    ASSERT_TRUE(packed_a);
    const std::string broken = "NotAPokemon||||tackle|serious|0,0,0,0,0,0||||50|";
    const BuildTeam bad = b;

    MatchSpec good;
    good.a = Seat{&a, &*packed_a, PlayerKind::Smart, "", {}};
    good.b = Seat{&b, &*packed_b, PlayerKind::Smart, "", {}};
    good.games = 2;
    MatchSpec failing = good;
    failing.b = Seat{&bad, &broken, PlayerKind::Random, "", {}};

    MatchOptions options;
    options.showdown_dir = VGC_ENGINE_DIR;
    options.threads = 2;
    const std::vector<MatchResult> results = play_matches(*dex, {failing, good}, options);
    EXPECT_FALSE(results[1].error);
    EXPECT_EQ(results[1].games(), 2);
}

TEST(Evolve, SmallRunFindsTeamsAndRecordsHistory){
    REQUIRE_DEX(dex);
    if (!engine_installed()) GTEST_SKIP() << "Showdown is not installed";
    const Data data;
    const MatchupTable matchups;
    const PairTable pairs;
    const TeamScorer scorer(matchups, data.usage, pairs);

    EvolveConfig config;
    config.population = 6;
    config.generations = 1;
    config.gauntlet_size = 2;
    config.games_per_opponent = 2;
    config.final_games = 2;
    config.results = 2;
    config.hall_size = 2;
    config.min_build_games = 0;
    const auto roster = load_roster(roster_path());
    ASSERT_TRUE(roster);
    config.allowed_species = *roster;
    config.showdown_dir = VGC_ENGINE_DIR;
    config.threads = 4;

    std::vector<int> generations;
    const auto result = evolve(*dex, data.usage, data.sets, scorer, config, [&](const GenerationReport& r){ generations.push_back(r.generation); });
    ASSERT_TRUE(result) << result.error().message;
    EXPECT_EQ(generations, (std::vector<int>{0, 1}));
    ASSERT_EQ(result->best.size(), 2u);
    EXPECT_GE(result->history.size(), 6u);
    EXPECT_GT(result->total_games, 0);
    EXPECT_GE(result->opponents.size(), 3u); // the seeds plus at least one champion
    EXPECT_FALSE(result->gauntlet.empty());
    for (int opp : result->gauntlet) EXPECT_LT(static_cast<size_t>(opp), result->opponents.size());
    for (const Individual& ind : result->best){
        EXPECT_TRUE(legal_team(*dex, ind.team, &*roster));
        EXPECT_GT(ind.games, 0);
        double wins = 0;
        int games = 0;
        for (int opp : result->gauntlet){
            const auto it = ind.record.find(opp);
            if (it == ind.record.end()) continue;
            wins += it->second.wins;
            games += it->second.games;
        }
        EXPECT_EQ(games, ind.games);
        EXPECT_DOUBLE_EQ(wins, ind.wins);
        EXPECT_LE(ind.wins, ind.games);
    }
}

TEST(Evolve, RealGauntletTakesTheTeamsThatWinFromSheets){
    REQUIRE_DEX(dex);
    const auto battles = load_battles(VGC_TEAM_DIR "/../../data/battles.json");
    if (!battles) GTEST_SKIP() << "no replay data";
    const auto gauntlet = real_gauntlet(*dex, *battles, 6, {});
    ASSERT_EQ(gauntlet.size(), 6u);
    for (const BuildTeam& team : gauntlet) EXPECT_TRUE(legal_team(*dex, team));
}
