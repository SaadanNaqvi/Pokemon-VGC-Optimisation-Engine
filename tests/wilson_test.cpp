#include <gtest/gtest.h>

#include "analysis/wilson.hpp"

TEST(Wilson, MatchesKnownValues){
    const Interval half = wilson_interval(5, 10);
    EXPECT_NEAR(half.low, 0.23659, 1e-5);
    EXPECT_NEAR(half.high, 0.76341, 1e-5);

    const Interval big = wilson_interval(50, 100);
    EXPECT_NEAR(big.low, 0.40383, 1e-5);
    EXPECT_NEAR(big.high, 0.59617, 1e-5);

    const Interval some = wilson_interval(30, 100);
    EXPECT_NEAR(some.low, 0.218948, 1e-5);
    EXPECT_NEAR(some.high, 0.39585, 1e-5);
}

TEST(Wilson, StaysInsideZeroAndOneAtTheExtremes){
    const Interval none = wilson_interval(0, 10);
    EXPECT_EQ(none.low, 0.0);
    EXPECT_NEAR(none.high, 0.27754, 1e-5);

    const Interval all = wilson_interval(10, 10);
    EXPECT_NEAR(all.low, 0.72246, 1e-5);
    EXPECT_EQ(all.high, 1.0);

    const Interval one = wilson_interval(1, 1);
    EXPECT_NEAR(one.low, 0.206543, 1e-5);
    EXPECT_EQ(one.high, 1.0);
}

TEST(Wilson, NoTrialsIsTheWholeRange){
    const Interval i = wilson_interval(0, 0);
    EXPECT_EQ(i.low, 0.0);
    EXPECT_EQ(i.high, 1.0);
    EXPECT_EQ(wilson_interval(3, -1).high, 1.0);
}

TEST(Wilson, AcceptsFractionalSuccesses){
    const Interval i = wilson_interval(7.5, 10);
    EXPECT_NEAR(i.low, 0.442176, 1e-5);
    EXPECT_NEAR(i.high, 0.919054, 1e-5);
}

TEST(Wilson, MoreDataNarrowsTheInterval){
    const Interval small = wilson_interval(5, 10);
    const Interval large = wilson_interval(500, 1000);
    EXPECT_LT(large.high - large.low, small.high - small.low);
}

TEST(Wilson, IsSymmetricAroundHalf){
    const Interval a = wilson_interval(3, 10);
    const Interval b = wilson_interval(7, 10);
    EXPECT_NEAR(a.low, 1.0 - b.high, 1e-12);
    EXPECT_NEAR(a.high, 1.0 - b.low, 1e-12);
}

TEST(Wilson, ClampsASuccessCountAboveN){
    EXPECT_EQ(wilson_interval(11, 10).high, 1.0);
}

TEST(Interval, ContainsIsInclusive){
    const Interval i{0.2, 0.4};
    EXPECT_TRUE(i.contains(0.2));
    EXPECT_TRUE(i.contains(0.3));
    EXPECT_TRUE(i.contains(0.4));
    EXPECT_FALSE(i.contains(0.5));
}
