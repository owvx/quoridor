cmake_minimum_required(VERSION 3.16)

project(quoridor LANGUAGES CXX)

include(CTest)

add_library(quoridor
    src/AlphaBetaBot.cpp
    src/Evaluation.cpp
    src/GreedyBot.cpp
    src/MinimaxBot.cpp
    src/QuoridorHelpers.cpp
    src/RandomBot.cpp
)

target_compile_features(quoridor PUBLIC cxx_std_17)
target_include_directories(quoridor PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/include")

if(BUILD_TESTING)
    add_executable(quoridor_helpers_tests tests/QuoridorHelpersTests.cpp)
    target_link_libraries(quoridor_helpers_tests PRIVATE quoridor)
    add_test(NAME quoridor_helpers_tests COMMAND quoridor_helpers_tests)
endif()
