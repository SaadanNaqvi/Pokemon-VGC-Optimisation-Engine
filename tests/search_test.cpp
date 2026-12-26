#include <gtest/gtest.h>

#include <set>

#include "analysis/search.hpp"

namespace{
    MatchupStats beats(){
        MatchupStats m;
        m.wins = 900;
        m.games = 1000;
        m.clusters = 1000;
        return m;
    }

    UsageStats used(int n){
        UsageStats u;
        u.used = n;
        return u;
    }

    // Threats A, B, C are common; X, Y, Z each beat exactly one of them; W beats nothing.
    struct World{
        MatchupTable matchups;
        UsageTable usage;
        PairTable pairs;
        SetTable sets;

        World(){
            usage["A"] = used(300);
            usage["B"] = used(200);
            usage["C"] = used(100);
            for (const char* n : {"X", "Y", "Z", "W"}) usage[n] = used(50);
            matchups["X"]["A"] = beats();
            matchups["Y"]["B"] = beats();
            matchups["Z"]["C"] = beats();
        }
    };

    SearchConfig config(size_t size){
        SearchConfig c;
        c.team_size = size;
        c.min_used = 1;
        c.min_build_games = 0;
        c.candidate_pool = 10;
        return c;
    }

    std::set<std::string> names(const ScoredTeam& t){ return {t.members.begin(), t.members.end()}; }
}

TEST(SearchTeams, FindsTheTeamThatCoversEveryThreat){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    const auto teams = search_teams(scorer, w.usage, w.sets, config(3));
    ASSERT_TRUE(teams) << teams.error().message;
    ASSERT_FALSE(teams->empty());
    EXPECT_EQ(names(teams->front()), (std::set<std::string>{"X", "Y", "Z"}));
}

TEST(SearchTeams, ResultsAreFullSortedAndDistinct){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(3);
    c.results = 8;
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams);
    EXPECT_EQ(teams->size(), 8u);

    std::set<std::set<std::string>> seen;
    for (size_t i = 0; i < teams->size(); ++i){
        EXPECT_EQ((*teams)[i].members.size(), 3u);
        EXPECT_EQ(names((*teams)[i]).size(), 3u);
        EXPECT_TRUE(seen.insert(names((*teams)[i])).second);
        if (i > 0) EXPECT_GE((*teams)[i - 1].score.total, (*teams)[i].score.total);
    }
}

TEST(SearchTeams, SeedIsKeptAndBannedIsNeverUsed){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(3);
    c.results = 20;
    c.seed = {"W"};
    c.banned = {"X"};
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams);
    for (const ScoredTeam& t : *teams){
        EXPECT_EQ(t.members.front(), "W");
        EXPECT_FALSE(names(t).contains("X"));
    }
    EXPECT_EQ(names(teams->front()), (std::set<std::string>{"W", "Y", "Z"}));
}

TEST(SearchTeams, FullSeedReturnsJustThatTeam){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(2);
    c.seed = {"X", "Y"};
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams);
    ASSERT_EQ(teams->size(), 1u);
    EXPECT_EQ(teams->front().members, c.seed);
}

TEST(SearchTeams, GreedyBeamStillFindsTheObviousTeam){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(3);
    c.beam_width = 1;
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams);
    EXPECT_EQ(names(teams->front()), (std::set<std::string>{"X", "Y", "Z"}));
}

TEST(SearchTeams, RejectsBadInput){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);

    SearchConfig c = config(3);
    c.seed = {"Nobody"};
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));

    c.seed = {"X", "X"};
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));

    c.seed = {"X", "Y", "Z", "W"};
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));

    c.seed = {"X"};
    c.banned = {"X"};
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));

    c = config(0);
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));

    c = config(3);
    c.beam_width = 0;
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));
}

TEST(SearchTeams, ErrorsWhenThePoolCannotFillATeam){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(3);
    c.min_used = 150;
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_FALSE(teams);
    EXPECT_NE(teams.error().message.find("available"), std::string::npos);
}

TEST(SearchTeams, CandidatesNeedBuildData){
    World w;
    w.sets["Y"].builds["sash|ab|n|m"] = BuildStats{100, 100, 60, 100};
    w.sets["Z"].builds["vest|ab|n|m"] = BuildStats{100, 5, 3, 5};
    w.sets["A"].builds["scarf|ab|n|m"] = BuildStats{100, 100, 60, 100};
    w.sets["B"].builds["leftovers|ab|n|m"] = BuildStats{100, 100, 60, 100};
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);

    SearchConfig c = config(3);
    c.min_build_games = 30;
    c.results = 20;
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams) << teams.error().message;
    ASSERT_FALSE(teams->empty());
    for (const ScoredTeam& t : *teams){
        EXPECT_FALSE(names(t).contains("X"));
        EXPECT_FALSE(names(t).contains("Z"));
        EXPECT_FALSE(names(t).contains("W"));
    }
    EXPECT_EQ(names(teams->front()), (std::set<std::string>{"A", "B", "Y"}));
}

TEST(SearchTeams, SeedIsExemptFromTheBuildRule){
    World w;
    w.sets["Y"].builds["sash|ab|n|m"] = BuildStats{100, 100, 60, 100};
    w.sets["A"].builds["vest|ab|n|m"] = BuildStats{100, 100, 60, 100};
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);

    SearchConfig c = config(3);
    c.min_build_games = 30;
    c.seed = {"X"};
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams) << teams.error().message;
    ASSERT_FALSE(teams->empty());
    EXPECT_EQ(names(teams->front()), (std::set<std::string>{"X", "Y", "A"}));
}

TEST(SearchTeams, ErrorsWhenNotEnoughPokemonHaveBuildData){
    World w;
    w.sets["Y"].builds["sash|ab|n|m"] = BuildStats{100, 100, 60, 100};
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    SearchConfig c = config(3);
    c.min_build_games = 30;
    EXPECT_FALSE(search_teams(scorer, w.usage, w.sets, c));
}

TEST(SearchTeams, DropsTeamsThatBreakTheItemClause){
    World w;
    for (const char* n : {"X", "Y", "Z"}) w.sets[n].builds["sash|ab|n|m"] = BuildStats{100, 100, 60, 100};
    w.sets["Z"].builds["scarf|ab|n|m"] = BuildStats{100, 100, 55, 100};
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);

    SearchConfig c = config(3);
    c.min_build_games = 30;
    c.candidate_pool = 3;
    c.results = 5;
    const auto teams = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(teams) << teams.error().message;
    ASSERT_EQ(teams->size(), 0u);

    c.candidate_pool = 3;
    w.sets["Y"].builds["vest|ab|n|m"] = BuildStats{100, 100, 50, 100};
    const auto fixed = search_teams(scorer, w.usage, w.sets, c);
    ASSERT_TRUE(fixed);
    ASSERT_EQ(fixed->size(), 1u);
    EXPECT_EQ(names(fixed->front()), (std::set<std::string>{"X", "Y", "Z"}));
}
