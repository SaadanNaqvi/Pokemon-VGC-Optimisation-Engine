#include <gtest/gtest.h>

#include "analysis/scorer.hpp"

namespace{
    MatchupStats cell(double wins, int games){
        MatchupStats m;
        m.wins = wins;
        m.games = games;
        m.clusters = games;
        return m;
    }

    UsageStats used(int n, int wins = 0, int losses = 0){
        UsageStats u;
        u.used = n;
        u.wins = wins;
        u.losses = losses;
        u.clusters = wins + losses;
        return u;
    }

    struct Fixture{
        MatchupTable matchups;
        UsageTable usage;
        PairTable pairs;

        Fixture(){
            usage["Threat"] = used(300);
            usage["Other"] = used(100);
            usage["Ace"] = used(50, 30, 20);
            usage["Support"] = used(50, 30, 20);
            usage["Weak"] = used(50, 20, 30);
        }
    };
}

TEST(TeamScorer, MetaIsTopBroughtAndWeightsSumToOne){
    Fixture f;
    ScorerConfig config;
    config.meta_size = 2;
    const TeamScorer scorer(f.matchups, f.usage, f.pairs, config);

    ASSERT_EQ(scorer.meta().size(), 2u);
    EXPECT_EQ(scorer.meta()[0].name, "Threat");
    EXPECT_EQ(scorer.meta()[1].name, "Other");
    EXPECT_DOUBLE_EQ(scorer.meta()[0].weight, 0.75);
    EXPECT_DOUBLE_EQ(scorer.meta()[0].weight + scorer.meta()[1].weight, 1.0);
}

TEST(TeamScorer, MatchupValueIsLowerBoundAndNeutralWhenUnknown){
    Fixture f;
    f.matchups["Ace"]["Threat"] = cell(900, 1000);
    f.matchups["Ace"]["Other"] = cell(2, 3);
    const TeamScorer scorer(f.matchups, f.usage, f.pairs);

    const double known = scorer.matchup_value("Ace", "Threat");
    EXPECT_GT(known, 0.85);
    EXPECT_LT(known, 0.9);
    EXPECT_DOUBLE_EQ(scorer.matchup_value("Ace", "Other"), 0.5);
    EXPECT_DOUBLE_EQ(scorer.matchup_value("Nobody", "Threat"), 0.5);
}

TEST(TeamScorer, BestAnswerPerThreatDrivesMatchupScore){
    Fixture f;
    f.matchups["Ace"]["Threat"] = cell(800, 1000);
    f.matchups["Weak"]["Threat"] = cell(300, 1000);
    ScorerConfig config;
    config.meta_size = 1;
    const TeamScorer scorer(f.matchups, f.usage, f.pairs, config);

    const double ace = scorer.matchup_value("Ace", "Threat");
    EXPECT_DOUBLE_EQ(scorer.score({"Ace"}).matchup, ace);
    EXPECT_DOUBLE_EQ(scorer.score({"Weak", "Ace"}).matchup, ace);
    EXPECT_LT(scorer.score({"Weak"}).matchup, ace);
}

TEST(TeamScorer, UncoveredThreatsArePenalisedByWeight){
    Fixture f;
    f.matchups["Weak"]["Threat"] = cell(300, 1000);
    f.matchups["Weak"]["Other"] = cell(800, 1000);
    ScorerConfig config;
    config.meta_size = 2;
    config.coverage_weight = 0.4;
    const TeamScorer scorer(f.matchups, f.usage, f.pairs, config);

    const TeamScore s = scorer.score({"Weak"});
    ASSERT_EQ(s.uncovered.size(), 1u);
    EXPECT_EQ(s.uncovered[0], "Threat");
    EXPECT_DOUBLE_EQ(s.coverage_penalty, 0.4 * 0.75);
    EXPECT_DOUBLE_EQ(s.total, s.matchup - s.coverage_penalty);
}

TEST(TeamScorer, SynergyIsPairLiftOverMembersAndIgnoresThinPairs){
    Fixture f;
    PairStats good;
    good.wins = 70;
    good.losses = 30;
    good.clusters = 100;
    f.pairs[pair_key("Ace", "Support")] = good;
    PairStats thin;
    thin.wins = 10;
    thin.clusters = 10;
    f.pairs[pair_key("Ace", "Weak")] = thin;
    const TeamScorer scorer(f.matchups, f.usage, f.pairs);

    const TeamScore s = scorer.score({"Ace", "Support", "Weak"});
    EXPECT_EQ(s.pairs_used, 1);
    EXPECT_NEAR(s.synergy, (0.7 - 0.6) / 3, 1e-12);
}

TEST(TeamScorer, EmptyTeamAndNoDataAreSafe){
    const MatchupTable matchups;
    const UsageTable usage;
    const PairTable pairs;
    const TeamScorer scorer(matchups, usage, pairs);
    const TeamScore s = scorer.score({});
    EXPECT_EQ(s.total, 0.0);
    EXPECT_TRUE(s.uncovered.empty());
}

TEST(TeamScorer, MirrorIsNeutralAndCovered){
    Fixture f;
    ScorerConfig config;
    config.meta_size = 1;
    const TeamScorer scorer(f.matchups, f.usage, f.pairs, config);
    EXPECT_DOUBLE_EQ(scorer.matchup_value("Threat", "Threat"), 0.5);
    EXPECT_TRUE(scorer.score({"Threat"}).uncovered.empty());
}
