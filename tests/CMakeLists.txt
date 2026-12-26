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
    wilson_test.cpp
    battle_text_test.cpp
    util_test.cpp
    battle_parser_test.cpp
    battle_loader_test.cpp
)
target_link_libraries(vgc_tests PRIVATE vgc_analysis_lib GTest::gtest_main)
target_compile_definitions(vgc_tests PRIVATE VGC_FIXTURE_DIR="${CMAKE_CURRENT_SOURCE_DIR}/fixtures")
target_compile_options(vgc_tests PRIVATE -Wall -Wextra -Wpedantic)

gtest_discover_tests(vgc_tests)
