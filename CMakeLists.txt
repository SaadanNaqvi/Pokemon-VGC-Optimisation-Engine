
cmake_minimum_required(VERSION 3.25)

project(VGCOptimisationEngine
    VERSION 0.1.0
    LANGUAGES CXX
)

# C++ standard
set(CMAKE_CXX_STANDARD 23)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# Generate compilation database for clangd
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)


# External Packages
find_package(cpr REQUIRED)
find_package(nlohmann_json REQUIRED)


# Executables

# Main engine
add_executable(vgc_engine
    src/main.cpp
)
target_include_directories(vgc_engine PRIVATE include)

# Shared code used by every stage (types, JSON helpers, battle parser + loader)
add_library(vgc_common STATIC
    src/common/util.cpp
    src/common/pokemon.cpp
    src/common/pokemon_json.cpp
    src/common/battle_loader.cpp
    src/common/battle_text.cpp
    src/common/battle_builder.cpp
    src/common/battle_parser.cpp
)
target_include_directories(vgc_common PUBLIC include)
target_link_libraries(vgc_common PUBLIC nlohmann_json::nlohmann_json)

# Data acquisition (regulation roster + Showdown replays + battle parser) as one executable
add_executable(data_acq
    src/data_acq/main.cpp
    src/data_acq/parse_stage.cpp
    src/data_acq/regulation_scraper.cpp
    src/data_acq/showdown_scraper.cpp
)
target_link_libraries(data_acq PRIVATE vgc_common cpr::cpr)


# Analysis (usage stats, simulation, ...) works off data/battles.json via vgc_common
add_library(vgc_analysis_lib STATIC
    src/analysis/usage.cpp
    src/analysis/stats.cpp
    src/analysis/sets.cpp
    src/analysis/pairs.cpp
    src/analysis/scorer.cpp
    src/analysis/search.cpp
    src/analysis/bring.cpp
    src/analysis/wilson.cpp
)
target_include_directories(vgc_analysis_lib PUBLIC include)
target_link_libraries(vgc_analysis_lib PUBLIC vgc_common)

add_executable(vgc_analysis
    src/analysis/main.cpp
)
target_link_libraries(vgc_analysis PRIVATE vgc_analysis_lib)


# Simulation: Showdown runs as a child process, everything that decides moves is C++
add_library(vgc_sim_lib STATIC
    src/sim/build.cpp
    src/sim/dex.cpp
    src/sim/mon.cpp
    src/sim/calc.cpp
    src/sim/protocol.cpp
    src/sim/engine_process.cpp
    src/sim/random_player.cpp
    src/sim/smart_player.cpp
    src/sim/lookahead.cpp
    src/sim/battle.cpp
    src/sim/match.cpp
    src/sim/paste.cpp
    src/sim/bring_plan.cpp
)
target_include_directories(vgc_sim_lib PUBLIC include)
target_link_libraries(vgc_sim_lib PUBLIC vgc_common)

find_package(Threads REQUIRED)
add_executable(vgc_sim src/sim/main.cpp)
target_link_libraries(vgc_sim PRIVATE vgc_sim_lib vgc_analysis_lib Threads::Threads)

# Pick the four and the leads for a match, from a pasted enemy team
add_executable(vgc_bring src/sim/bring_main.cpp)
target_link_libraries(vgc_bring PRIVATE vgc_sim_lib vgc_analysis_lib Threads::Threads)

# Evolutionary team search: builds teams from the analysis data and tests them in the simulator
add_library(vgc_evolve_lib STATIC
    src/sim/team_pool.cpp
    src/sim/evolve.cpp
)
target_include_directories(vgc_evolve_lib PUBLIC include)
target_link_libraries(vgc_evolve_lib PUBLIC vgc_sim_lib vgc_analysis_lib Threads::Threads)

add_executable(vgc_evolve src/sim/evolve_main.cpp)
target_link_libraries(vgc_evolve PRIVATE vgc_evolve_lib)


# Tests
option(VGC_BUILD_TESTS "Build unit tests" ON)
if(VGC_BUILD_TESTS)
    enable_testing()
    add_subdirectory(tests)
endif()


# Compiler warnings
option(VGC_WARNINGS_AS_ERRORS "Treat compiler warnings as errors" OFF)

foreach(tgt vgc_engine vgc_common data_acq vgc_analysis_lib vgc_analysis vgc_sim_lib vgc_sim vgc_bring vgc_evolve_lib vgc_evolve)
    target_compile_options(${tgt} PRIVATE
        -Wall -Wextra -Wpedantic
        -Wshadow -Wnon-virtual-dtor -Wold-style-cast -Wnull-dereference
    )
    if(VGC_WARNINGS_AS_ERRORS)
        target_compile_options(${tgt} PRIVATE -Werror)
    endif()
endforeach()
