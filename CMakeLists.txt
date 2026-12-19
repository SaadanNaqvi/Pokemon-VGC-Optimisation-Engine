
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


# Executable
add_executable(vgc_engine
    src/main.cpp
)

target_link_libraries(vgc_engine PRIVATE cpr::cpr)
target_include_directories(vgc_engine PRIVATE include)

# Compiler warnings
target_compile_options(vgc_engine PRIVATE
    -Wall
    -Wextra
    -Wpedantic
)
