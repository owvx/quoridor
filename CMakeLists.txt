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

add_executable(quoridor_cli src/main.cpp)
target_link_libraries(quoridor_cli PRIVATE quoridor)

add_executable(quoridor_bonus_benchmark src/bonus_benchmark.cpp)
target_link_libraries(quoridor_bonus_benchmark PRIVATE quoridor)

find_package(Qt6 QUIET COMPONENTS Widgets Concurrent)
if(Qt6_FOUND)
    add_executable(quoridor_gui WIN32
        src/gui/main.cpp
        src/gui/MainWindow.cpp
        src/gui/BoardWidget.cpp
    )
    target_link_libraries(quoridor_gui PRIVATE
        quoridor Qt6::Widgets Qt6::Concurrent)

    if(WIN32)
        get_filename_component(
            QUORIDOR_QT_INSTALL_PREFIX "${Qt6_DIR}/../../.." ABSOLUTE)
        find_program(QUORIDOR_WINDEPLOYQT windeployqt
            HINTS "${QUORIDOR_QT_INSTALL_PREFIX}/bin")
        if(QUORIDOR_WINDEPLOYQT)
            add_custom_command(TARGET quoridor_gui POST_BUILD
                COMMAND "${QUORIDOR_WINDEPLOYQT}" --no-translations
                        "$<TARGET_FILE:quoridor_gui>"
                COMMENT "Deploying Qt runtime for quoridor_gui")
        else()
            message(WARNING
                "windeployqt was not found; quoridor_gui may need Qt's bin "
                "directory on PATH at runtime.")
        endif()
    endif()
else()
    message(STATUS "Qt6 Widgets not found; quoridor_gui will not be built.")
endif()

if(BUILD_TESTING AND EXISTS "${CMAKE_CURRENT_SOURCE_DIR}/tests/QuoridorHelpersTests.cpp")
    add_executable(quoridor_helpers_tests tests/QuoridorHelpersTests.cpp)
    target_link_libraries(quoridor_helpers_tests PRIVATE quoridor)
    add_test(NAME quoridor_helpers_tests COMMAND quoridor_helpers_tests)
    add_test(
        NAME quoridor_bonus_benchmark
        COMMAND quoridor_bonus_benchmark 2 0 20)
elseif(BUILD_TESTING)
    message(WARNING
        "BUILD_TESTING is enabled, but tests/QuoridorHelpersTests.cpp is missing; "
        "the helper test target will not be available.")
endif()
