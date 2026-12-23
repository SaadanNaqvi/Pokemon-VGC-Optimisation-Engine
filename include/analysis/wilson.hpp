#pragma once

struct Interval{
    double low = 0.0;
    double high = 1.0;

    [[nodiscard]]
    bool contains(double x) const{ return low <= x && x <= high; }
};

// Wilson score interval for `successes` out of `n` trials (z = 1.96 is 95%).
// successes may be fractional (a mirror match counts half). n <= 0 gives [0, 1].
[[nodiscard]]
Interval wilson_interval(double successes, double n, double z = 1.96);
