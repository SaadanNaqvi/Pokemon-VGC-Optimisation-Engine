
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

# Shared code used by every stage (types, JSON helpers, battle loader)
add_library(vgc_common STATIC
    src/common/util.cpp
    src/common/battle_loader.cpp
)
target_include_directories(vgc_common PUBLIC include)
target_link_libraries(vgc_common PUBLIC nlohmann_json::nlohmann_json)

# Data acquisition (regulation roster + Showdown replays + battle parser) as one executable
add_executable(data_acq
    src/data_acq/main.cpp
    src/data_acq/battle_parser.cpp
    src/data_acq/regulation_scraper.cpp
    src/data_acq/showdown_scraper.cpp
)
target_link_libraries(data_acq PRIVATE vgc_common cpr::cpr)


# Compiler warnings
foreach(tgt vgc_engine vgc_common data_acq)
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
