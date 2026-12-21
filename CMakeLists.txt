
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

# Regulation allowed scraper

add_executable(regulation_allowed_scraper
    src/data_acq/regulation_allowed_scraper.cpp
)

add_executable(showdown_scraper
    src/data_acq/showdown_scraper.cpp
)

target_include_directories(regulation_allowed_scraper PRIVATE include)
target_include_directories(showdown_scraper PRIVATE include)
target_link_libraries(regulation_allowed_scraper PRIVATE cpr::cpr nlohmann_json::nlohmann_json)
target_link_libraries(showdown_scraper PRIVATE cpr::cpr nlohmann_json::nlohmann_json)


# Compiler warnings
target_compile_options(vgc_engine PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
