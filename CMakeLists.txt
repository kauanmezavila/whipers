cmake_minimum_required(VERSION 3.16)

project(Whispers
    VERSION 0.1.0
    LANGUAGES C
)

set(CMAKE_C_STANDARD 17)
set(CMAKE_C_STANDARD_REQUIRED ON)

find_package(raylib REQUIRED)

add_executable(whispers
    src/main.c
    src/player/player.c
    src/world/world.c
    src/render/blur.c
    src/render/ascension.c
    src/ui/dialogue.c
    src/weapon/weapon.c
    src/enemy/enemy.c
)

target_include_directories(whispers
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

target_link_libraries(whispers
    PRIVATE
        raylib
)

if(UNIX AND NOT APPLE)
    target_link_libraries(whispers
        PRIVATE
            m
    )
endif()
