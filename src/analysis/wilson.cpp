#include "analysis/wilson.hpp"

#include <algorithm>
#include <cmath>

Interval wilson_interval(double successes, double n, double z){
    if (n <= 0.0) return {};

    const double p = std::clamp(successes / n, 0.0, 1.0);
    const double z2 = z * z;
    const double denom = 1.0 + z2 / n;
    const double center = (p + z2 / (2.0 * n)) / denom;
    const double half = z * std::sqrt(p * (1.0 - p) / n + z2 / (4.0 * n * n)) / denom;

    return {std::max(0.0, center - half), std::min(1.0, center + half)};
}
