find_package(GTest REQUIRED)
include(GoogleTest)

add_executable(vgc_tests
    pokemon_test.cpp
    battle_entry_test.cpp
    usage_test.cpp
    stats_test.cpp
    sets_test.cpp
    pairs_test.cpp
    scorer_test.cpp
    search_test.cpp
    bring_test.cpp
    sim_dex_test.cpp
    sim_mon_test.cpp
    sim_calc_test.cpp
    sim_protocol_test.cpp
    sim_player_test.cpp
    sim_battle_test.cpp
    evolve_test.cpp
    bring_tool_test.cpp
    wilson_test.cpp
    battle_text_test.cpp
    util_test.cpp
    battle_parser_test.cpp
    battle_loader_test.cpp
)
target_link_libraries(vgc_tests PRIVATE vgc_analysis_lib vgc_sim_lib vgc_evolve_lib GTest::gtest_main)
target_compile_definitions(vgc_tests PRIVATE
    VGC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures"
    VGC_DEX_JSON="${CMAKE_CURRENT_SOURCE_DIR}/../sim/generated/dex.json"
    VGC_ENGINE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../sim/vendor/pokemon-showdown"
    VGC_TEAM_DIR="${CMAKE_CURRENT_SOURCE_DIR}/../sim/teams")
target_compile_options(vgc_tests PRIVATE -Wall -Wextra -Wpedantic)

gtest_discover_tests(vgc_tests)
