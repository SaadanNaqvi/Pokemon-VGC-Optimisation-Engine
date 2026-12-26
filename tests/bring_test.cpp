#include <gtest/gtest.h>

#include <set>

#include "analysis/bring.hpp"

namespace{
    MatchupStats beats(){
        MatchupStats m;
        m.wins = 900;
        m.games = 1000;
        m.clusters = 1000;
        return m;
    }

    UsageStats used(int in_team, int brought, int lead = 0){
        UsageStats u;
        u.in_team = in_team;
        u.used = brought;
        u.lead = lead;
        return u;
    }

    struct World{
        MatchupTable matchups;
        UsageTable usage;
        PairTable pairs;

        World(){
            usage["A"] = used(100, 100);
            usage["B"] = used(100, 100);
            usage["C"] = used(100, 100);
            for (const char* n : {"X", "Y", "Z", "W", "V"}) usage[n] = used(100, 50);
            matchups["X"]["A"] = beats();
            matchups["Y"]["B"] = beats();
            matchups["Z"]["C"] = beats();
        }
    };

    std::set<std::string> names(const BringChoice& c){ return {c.members.begin(), c.members.end()}; }

    BringConfig bring(size_t size, size_t results = 3){
        BringConfig c;
        c.bring_size = size;
        c.results = results;
        return c;
    }
}

TEST(SelectBring, PicksTheMembersThatAnswerTheirTeam){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    const auto r = select_bring(scorer, w.usage, {"X", "Y", "Z", "W", "V"}, {"A", "B", "C"}, bring(3));
    ASSERT_TRUE(r) << r.error().message;
    ASSERT_FALSE(r->empty());
    EXPECT_EQ(names(r->front()), (std::set<std::string>{"X", "Y", "Z"}));
    EXPECT_TRUE(r->front().score.uncovered.empty());
}

TEST(SelectBring, ResultsAreSortedDistinctAndCapped){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    const auto r = select_bring(scorer, w.usage, {"X", "Y", "Z", "W", "V"}, {"A", "B", "C"}, bring(3, 4));
    ASSERT_TRUE(r);
    EXPECT_EQ(r->size(), 4u);
    std::set<std::set<std::string>> seen;
    for (size_t i = 0; i < r->size(); ++i){
        EXPECT_EQ((*r)[i].members.size(), 3u);
        EXPECT_TRUE(seen.insert(names((*r)[i])).second);
        if (i > 0) EXPECT_GE((*r)[i - 1].score.total, (*r)[i].score.total);
    }

    const auto all = select_bring(scorer, w.usage, {"X", "Y", "Z", "W", "V"}, {"A"}, bring(3, 100));
    ASSERT_TRUE(all);
    EXPECT_EQ(all->size(), 10u);
}

TEST(SelectBring, ThreatsCountByHowOftenTheyAreBrought){
    World w;
    w.usage["B"] = used(100, 5);
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    const auto r = select_bring(scorer, w.usage, {"X", "Y", "W"}, {"A", "B"}, bring(1));
    ASSERT_TRUE(r);
    EXPECT_EQ(r->front().members, std::vector<std::string>{"X"});
}

TEST(SelectBring, FullBringIsTheWholeTeam){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    const auto r = select_bring(scorer, w.usage, {"X", "Y"}, {"A"}, bring(2));
    ASSERT_TRUE(r);
    ASSERT_EQ(r->size(), 1u);
    EXPECT_EQ(names(r->front()), (std::set<std::string>{"X", "Y"}));
}

TEST(SelectBring, RejectsBadInput){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Y"}, {"A"}, bring(3)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Y", "Z"}, {}, bring(2)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Nobody", "Z"}, {"A"}, bring(2)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Y", "Z"}, {"Nobody"}, bring(2)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "X", "Z"}, {"A"}, bring(2)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Y", "Z"}, {"A", "A"}, bring(2)));
    EXPECT_FALSE(select_bring(scorer, w.usage, {"X", "Y", "Z"}, {"A"}, bring(0)));
}

TEST(SelectBring, LeadsAreWeightedByLeadRateNotBringRate){
    World w;
    w.usage["A"] = used(100, 100, 90);
    w.usage["B"] = used(100, 100, 0);
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);

    BringConfig leads = bring(1);
    leads.by_lead = true;
    const auto r = select_bring(scorer, w.usage, {"X", "Y", "W"}, {"A", "B"}, leads);
    ASSERT_TRUE(r) << r.error().message;
    EXPECT_EQ(r->front().members, std::vector<std::string>{"X"});

    w.usage["A"] = used(100, 100, 0);
    w.usage["B"] = used(100, 100, 90);
    const TeamScorer swapped(w.matchups, w.usage, w.pairs);
    const auto s = select_bring(swapped, w.usage, {"X", "Y", "W"}, {"A", "B"}, leads);
    ASSERT_TRUE(s);
    EXPECT_EQ(s->front().members, std::vector<std::string>{"Y"});
}

TEST(SelectBring, NoLeadDataFallsBackToEqualWeights){
    World w;
    const TeamScorer scorer(w.matchups, w.usage, w.pairs);
    BringConfig leads = bring(2);
    leads.by_lead = true;
    const auto r = select_bring(scorer, w.usage, {"X", "Y", "W"}, {"A", "B"}, leads);
    ASSERT_TRUE(r);
    EXPECT_EQ(names(r->front()), (std::set<std::string>{"X", "Y"}));
}
