cmake_minimum_required(VERSION 3.16)
project(DeckbuilderCoop LANGUAGES C CXX)

set(COOP_STANDALONE OFF)
if(CMAKE_SOURCE_DIR STREQUAL CMAKE_CURRENT_SOURCE_DIR)
    set(COOP_STANDALONE ON)
endif()
option(COOP_BUILD_DEMO "Build the command-line LAN demo" ${COOP_STANDALONE})
option(COOP_BUILD_COCOS "Build the Cocos2d-x desktop demo" OFF)
option(COOP_BUILD_TESTS "Build the LAN and intent regression tests" ${COOP_STANDALONE})

add_library(deck_coop STATIC
    src/BattleView.cpp
    src/LanSession.cpp
    src/Tcp.cpp
    src/Wire.cpp
)
target_include_directories(deck_coop PUBLIC include)
target_compile_features(deck_coop PUBLIC cxx_std_17)
if(WIN32)
    target_compile_definitions(deck_coop PRIVATE NOMINMAX WIN32_LEAN_AND_MEAN)
    target_link_libraries(deck_coop PRIVATE ws2_32)
endif()
if(MSVC)
    target_compile_options(deck_coop PUBLIC /utf-8)
endif()

if(COOP_BUILD_DEMO OR COOP_BUILD_COCOS OR COOP_BUILD_TESTS)
    if(NOT TARGET battle_core)
        if(COOP_BUILD_TESTS)
            add_subdirectory(battle-core)
            set_target_properties(battle_demo PROPERTIES EXCLUDE_FROM_ALL TRUE)
        else()
            add_subdirectory(battle-core EXCLUDE_FROM_ALL)
        endif()
    endif()
    add_library(deck_coop_adventure STATIC integration/AdventureBattle.cpp)
    target_include_directories(deck_coop_adventure PUBLIC integration)
    target_link_libraries(deck_coop_adventure PUBLIC deck_coop battle_core)
endif()

if(COOP_BUILD_DEMO)
    find_package(Threads REQUIRED)
    add_executable(coop_demo demo/main.cpp)
    target_link_libraries(coop_demo PRIVATE deck_coop_adventure Threads::Threads)
endif()

if(COOP_BUILD_TESTS)
    enable_testing()
    find_package(Threads REQUIRED)
    add_executable(coop_tests tests/CoopTests.cpp)
    target_include_directories(coop_tests PRIVATE src)
    target_link_libraries(coop_tests PRIVATE deck_coop_adventure Threads::Threads)
    add_test(NAME coop_tests COMMAND coop_tests)
endif()

if(COOP_BUILD_COCOS)
    add_subdirectory(cocos)
endif()
