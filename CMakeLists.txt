cmake_minimum_required(VERSION 3.20)
project(xmpp_tictactoe C)

set(CMAKE_C_STANDARD 11)

set(HOMEBREW_PREFIX "/opt/homebrew")

include_directories(
        ${CMAKE_SOURCE_DIR}/include
        ${HOMEBREW_PREFIX}/include
)

link_directories(${HOMEBREW_PREFIX}/lib)

set(SOURCES
        src/game.c
        src/board.c
        src/xmpp_client.c
)

add_executable(xmpp_tictactoe ${SOURCES})

find_package(Threads REQUIRED)

target_link_libraries(xmpp_tictactoe
        strophe
        Threads::Threads
)
