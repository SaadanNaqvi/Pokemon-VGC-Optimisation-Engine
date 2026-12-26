#pragma once

#include <gtest/gtest.h>

#include <fstream>
#include <string>

#include "sim/calc.hpp"
#include "sim/dex.hpp"
#include "sim/mon.hpp"

// The dex is generated from the Showdown engine (npm run setup in sim/); tests that need it skip when it is missing.
inline const Dex* shared_dex(){
    static const auto loaded = Dex::load(VGC_DEX_JSON);
    if (!loaded) ADD_FAILURE_AT(__FILE__, __LINE__) << loaded.error().message;
    return loaded ? &*loaded : nullptr;
}

#define REQUIRE_DEX(name) \
    const Dex* name = shared_dex(); \
    if (!name) GTEST_SKIP() << "dex not loaded (run `npm run setup` in sim/ if sim/generated/dex.json is missing)"

inline Build build(const char* species, const char* item, const char* ability, const char* nature, std::vector<std::string> moves){
    return Build{species, item, ability, nature, std::move(moves)};
}

inline Mon mon(const Dex& dex, const Build& b){
    auto m = make_mon(dex, b);
    EXPECT_TRUE(m) << (m ? "" : m.error().message);
    return m ? *m : Mon{};
}
