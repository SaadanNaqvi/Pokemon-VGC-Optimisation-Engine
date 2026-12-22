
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

# Data acquisition (regulation roster + Showdown replays) as one executable
add_executable(data_acq
    src/data_acq/main.cpp
    src/data_acq/util.cpp
    src/data_acq/battle_parser.cpp
    src/data_acq/regulation_scraper.cpp
    src/data_acq/showdown_scraper.cpp
)
target_include_directories(data_acq PRIVATE include)
target_link_libraries(data_acq PRIVATE cpr::cpr nlohmann_json::nlohmann_json)


# Compiler warnings
foreach(tgt vgc_engine data_acq)
    target_compile_options(${tgt} PRIVATE -Wall -Wextra -Wpedantic)
endforeach()
