# Build:  cmake -S . -B build && cmake --build build && ctest --test-dir build
cmake_minimum_required(VERSION 3.20)
project(hardaware CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_compile_options(-Wall -Wextra -Wpedantic -Werror)

# One library per pipeline phase would be nicer later; start with one.
add_library(hardaware_core
    src/source.cpp
    src/diag.cpp
    src/lexer.cpp
)
target_include_directories(hardaware_core PUBLIC include)

add_executable(hardaware src/main.cpp)
target_link_libraries(hardaware PRIVATE hardaware_core)

# Next dependencies, added when we need them (FetchContent):
#   nlohmann_json
