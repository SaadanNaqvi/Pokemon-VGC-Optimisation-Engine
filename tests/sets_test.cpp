#include <gtest/gtest.h>

#include "analysis/sets.hpp"

namespace{
    Pokemon built(const char* name, const char* item, std::vector<std::string> moves, bool brought = true){
        Pokemon p(name);
        p.set_item(item);
        p.set_ability("Intimidate");
        p.set_nature("Jolly");
        p.set_moves(std::move(moves));
        if (brought) p.mark_brought(false);
        return p;
    }

    BattleEntry battle(const std::string& winner, bool sheets = true){
        static int next = 0;
        BattleEntry b;
        b.id = "s" + std::to_string(++next);
        b.player1 = "Ash";
        b.player2 = "Gary";
        b.winner = winner;
        b.sheet1 = sheets;
        b.sheet2 = sheets;
        return b;
    }
}

TEST(BuildKey, NormalisedAndMoveOrderIndependent){
    const Pokemon a = built("Sneasler", "Focus Sash", {"Fake Out", "Close Combat"});
    const Pokemon b = built("Sneasler", "focussash", {"closecombat", "fakeout"});
    EXPECT_EQ(build_key(a), build_key(b));
    EXPECT_EQ(build_key(a), "focussash|intimidate|jolly|closecombat+fakeout");
}

TEST(BuildKey, DifferentItemIsDifferentBuild){
    EXPECT_NE(build_key(built("Sneasler", "Focus Sash", {"Fake Out"})), build_key(built("Sneasler", "Choice Scarf", {"Fake Out"})));
}

TEST(TopCounts, SortedByCountThenNameAndTruncated){
    const Counts c{{"b", 2}, {"a", 2}, {"c", 5}, {"d", 1}};
    const auto top = top_counts(c, 3);
    ASSERT_EQ(top.size(), 3u);
    EXPECT_EQ(top[0], (std::pair<std::string, int>{"c", 5}));
    EXPECT_EQ(top[1].first, "a");
    EXPECT_EQ(top[2].first, "b");
    EXPECT_EQ(top_counts(c, 10).size(), 4u);
    EXPECT_TRUE(top_counts({}, 3).empty());
}

TEST(ComputeSets, CountsPiecesAndBuilds){
    BattleEntry a = battle("Ash");
    a.team1 = {built("Sneasler", "Focus Sash", {"Fake Out", "Close Combat"})};
    a.team2 = {built("Sneasler", "Choice Scarf", {"Fake Out", "Dire Claw"})};

    BattleEntry b = battle("Gary");
    b.team1 = {built("Sneasler", "Focus Sash", {"Close Combat", "Fake Out"})};
    b.team2 = {built("Rillaboom", "Assault Vest", {"Grassy Glide"})};

    const SetTable table = compute_sets({a, b});
    const SetStats& s = table.at("Sneasler");
    EXPECT_EQ(s.sheets, 3);
    EXPECT_EQ(s.items.at("focussash"), 2);
    EXPECT_EQ(s.items.at("choicescarf"), 1);
    EXPECT_EQ(s.moves.at("fakeout"), 3);
    EXPECT_EQ(s.moves.at("direclaw"), 1);
    EXPECT_EQ(s.abilities.at("intimidate"), 3);
    EXPECT_EQ(s.builds.size(), 2u);
}

TEST(ComputeSets, WinsGamesAndClusters){
    const std::vector<std::string> moves{"Fake Out"};
    BattleEntry a = battle("Ash");
    a.team1 = {built("Sneasler", "Focus Sash", moves)};
    BattleEntry b = battle("Gary");
    b.team1 = {built("Sneasler", "Focus Sash", moves)};

    const SetTable table = compute_sets({a, b});
    const BuildStats& build = table.at("Sneasler").builds.begin()->second;
    EXPECT_EQ(build.sheets, 2);
    EXPECT_EQ(build.games, 2);
    EXPECT_EQ(build.wins, 1);
    EXPECT_EQ(build.clusters, 2);
    EXPECT_DOUBLE_EQ(build.win_rate(), 0.5);
    EXPECT_TRUE(build.win_interval().contains(0.5));
}

TEST(ComputeSets, SameSeriesIsOneCluster){
    const std::vector<std::string> moves{"Fake Out"};
    BattleEntry a = battle("Ash");
    BattleEntry b = battle("Ash");
    a.series_id = b.series_id = "bo3-1";
    a.team1 = {built("Sneasler", "Focus Sash", moves)};
    b.team1 = {built("Sneasler", "Focus Sash", moves)};

    const SetTable table = compute_sets({a, b});
    const BuildStats& build = table.at("Sneasler").builds.begin()->second;
    EXPECT_EQ(build.games, 2);
    EXPECT_EQ(build.clusters, 1);
}

TEST(ComputeSets, NotBroughtCountsSheetButNotGames){
    BattleEntry a = battle("Ash");
    a.team1 = {built("Sneasler", "Focus Sash", {"Fake Out"}, false)};
    const SetTable table = compute_sets({a});
    const BuildStats& build = table.at("Sneasler").builds.begin()->second;
    EXPECT_EQ(build.sheets, 1);
    EXPECT_EQ(build.games, 0);
    EXPECT_DOUBLE_EQ(build.win_rate(), 0.0);
}

TEST(ComputeSets, NoWinnerCountsSheetButNotGames){
    BattleEntry a = battle("");
    a.team1 = {built("Sneasler", "Focus Sash", {"Fake Out"})};
    const SetTable table = compute_sets({a});
    const BuildStats& build = table.at("Sneasler").builds.begin()->second;
    EXPECT_EQ(build.sheets, 1);
    EXPECT_EQ(build.games, 0);
}

TEST(ComputeSets, SkipsBattlesWithoutSheetsAndBuildlessMembers){
    BattleEntry nosheet = battle("Ash", false);
    nosheet.team1 = {built("Sneasler", "Focus Sash", {"Fake Out"})};
    BattleEntry bare = battle("Ash");
    bare.team1 = {Pokemon("Rillaboom")};
    EXPECT_TRUE(compute_sets({nosheet, bare}).empty());
}

TEST(ComputeSets, CosmeticFormsShareAKey){
    BattleEntry a = battle("Ash");
    a.team1 = {built("Vivillon-Pokeball", "Focus Sash", {"Hurricane"}), built("Vivillon", "Focus Sash", {"Hurricane"})};
    EXPECT_EQ(compute_sets({a}).at("Vivillon").sheets, 2);
}

TEST(BestBuild, PicksHighestLowerBoundAboveMinGames){
    SetStats s;
    s.builds["lucky"] = BuildStats{3, 3, 3, 3};
    s.builds["solid"] = BuildStats{200, 200, 130, 200};
    s.builds["meh"] = BuildStats{200, 200, 90, 200};

    const BuildEntry* best = best_build(s, 20);
    ASSERT_NE(best, nullptr);
    EXPECT_EQ(best->first, "solid");
    EXPECT_EQ(best_build(s, 1000), nullptr);
    EXPECT_EQ(best_build(SetStats{}, 1), nullptr);
}

TEST(MegaStone, MatchesSpeciesStonesOnly){
    EXPECT_TRUE(is_mega_stone("Salamence", "salamencite"));
    EXPECT_TRUE(is_mega_stone("Charizard", "Charizardite Y"));
    EXPECT_TRUE(is_mega_stone("Garchomp", "garchompitez"));
    EXPECT_TRUE(is_mega_stone("Floette-Eternal", "floettite"));
    EXPECT_TRUE(is_mega_stone("Raichu", "Raichunite X"));
    EXPECT_FALSE(is_mega_stone("Salamence", "Choice Scarf"));
    EXPECT_FALSE(is_mega_stone("Clefable", "Eviolite"));
    EXPECT_FALSE(is_mega_stone("Salamence", "garchompite"));
}

TEST(BuildItem, IsTheFirstField){
    EXPECT_EQ(build_item("focussash|intimidate|jolly|fakeout"), "focussash");
}

namespace{
    SetStats with_builds(std::initializer_list<std::pair<const char*, BuildStats>> builds){
        SetStats s;
        for (const auto& [key, stats] : builds) s.builds[key] = stats;
        return s;
    }

    BuildStats record(int games, int wins){
        return BuildStats{games, games, wins, games};
    }
}

TEST(AssignBuilds, PicksBestBuildPerMember){
    SetTable sets;
    sets["A"] = with_builds({{"sash|ab|jolly|m", record(200, 130)}, {"scarf|ab|jolly|m", record(200, 100)}});
    const auto picks = assign_builds(sets, {"A"}, 20);
    ASSERT_EQ(picks.size(), 1u);
    EXPECT_TRUE(picks[0].has_build);
    EXPECT_EQ(picks[0].item, "sash");
    EXPECT_EQ(picks[0].stats.games, 200);
}

TEST(AssignBuilds, ItemClauseForcesTheBetterTotal){
    SetTable sets;
    sets["A"] = with_builds({{"sash|ab|n|m", record(500, 350)}, {"scarf|ab|n|m", record(500, 300)}});
    sets["B"] = with_builds({{"sash|ab|n|m", record(500, 340)}, {"vest|ab|n|m", record(500, 335)}});
    const auto picks = assign_builds(sets, {"A", "B"}, 20);
    EXPECT_NE(picks[0].item, picks[1].item);
    EXPECT_EQ(picks[0].item, "sash");
    EXPECT_EQ(picks[1].item, "vest");
}

TEST(AssignBuilds, MissingOrThinMembersHaveNoBuild){
    SetTable sets;
    sets["A"] = with_builds({{"sash|ab|n|m", record(5, 5)}});
    sets["B"] = with_builds({{"scarf|ab|n|m", record(100, 60)}});
    const auto picks = assign_builds(sets, {"A", "B", "Nobody"}, 20);
    EXPECT_FALSE(picks[0].has_build);
    EXPECT_TRUE(picks[1].has_build);
    EXPECT_FALSE(picks[2].has_build);
    EXPECT_EQ(picks[2].species, "Nobody");
}

TEST(AssignBuilds, FlagsMegaStonesAndNeverRepeatsAnItem){
    SetTable sets;
    sets["Salamence"] = with_builds({{"salamencite|intimidate|jolly|m", record(100, 60)}});
    sets["Garchomp"] = with_builds({{"garchompitez|roughskin|jolly|m", record(100, 55)}, {"choicescarf|roughskin|jolly|m", record(100, 50)}});
    const auto picks = assign_builds(sets, {"Salamence", "Garchomp"}, 20);
    EXPECT_TRUE(picks[0].mega);
    EXPECT_TRUE(picks[1].mega);
    EXPECT_EQ(picks[1].item, "garchompitez");
}

TEST(AssignBuilds, FillingMoreMembersBeatsBetterBuilds){
    SetTable sets;
    sets["A"] = with_builds({{"sash|ab|n|m", record(500, 400)}, {"vest|ab|n|m", record(500, 200)}});
    sets["B"] = with_builds({{"sash|ab|n|m", record(500, 300)}});
    const auto picks = assign_builds(sets, {"A", "B"}, 20);
    EXPECT_TRUE(picks[0].has_build);
    EXPECT_TRUE(picks[1].has_build);
    EXPECT_EQ(picks[0].item, "vest");
    EXPECT_EQ(picks[1].item, "sash");
}
