cmake_minimum_required(VERSION 3.24)
project(browser-party-games VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# The engine, at a pinned commit so that every build uses the same one. To move to a newer engine,
# change the commit; if the engine's conanfile.py changed, copy its versions and its conan.lock here.
# To work on both at once, pass -DPLR_ENGINE_DIR=/path/to/plr-engine.
set(PLR_ENGINE_COMMIT f2aa352c2dee5a97253e980d8e23f5c52889cf37 CACHE STRING "plr-engine commit to fetch when PLR_ENGINE_DIR is empty")
set(PLR_ENGINE_DIR "" CACHE PATH "plr-engine checkout to build against (overrides PLR_ENGINE_COMMIT)")

set(PLR_BUILD_TESTS OFF CACHE BOOL "" FORCE)
set(PLR_BUILD_EXAMPLES OFF CACHE BOOL "" FORCE)
if(NOT EMSCRIPTEN)
    set(PLR_BUILD_TESTING_SUPPORT ON CACHE BOOL "" FORCE) # plr-golden, plr_add_render_test
endif()

include(FetchContent)
if(PLR_ENGINE_DIR)
    add_subdirectory(${PLR_ENGINE_DIR} plr-engine)
else()
    FetchContent_Declare(plr-engine
        GIT_REPOSITORY https://github.com/Topxic/plr-engine.git
        GIT_TAG ${PLR_ENGINE_COMMIT})
    FetchContent_MakeAvailable(plr-engine)
    set(PLR_ENGINE_DIR ${plr-engine_SOURCE_DIR})
endif()

# 2D physics, at the commit of v3.2.0. Conan has only older versions.
FetchContent_Declare(box2d
    GIT_REPOSITORY https://github.com/erincatto/box2d.git
    GIT_TAG 178495ba35695aefe9c321e569d2277f06db3b90)
FetchContent_MakeAvailable(box2d)

if(NOT EMSCRIPTEN)
    enable_testing()
    find_package(doctest REQUIRED)
endif()

# Every folder games/<name> with a main.cpp is a game; README.md describes the files in it.
# Desktop: shaders are read from the source tree at runtime (hot reload).
# Web: shaders are compiled at build time and preloaded into the wasm file system under /app, so
# the same `GAME_DIR "/shaders/x.frag"` path works in both.
function(add_game name)
    set(dir ${CMAKE_CURRENT_SOURCE_DIR}/games/${name})
    file(GLOB_RECURSE shaders RELATIVE ${dir}/shaders CONFIGURE_DEPENDS
         ${dir}/shaders/*.vert ${dir}/shaders/*.frag ${dir}/shaders/*.comp)
    add_executable(${name} ${dir}/main.cpp)
    target_link_libraries(${name} PRIVATE plr::plr box2d::box2d)
    target_compile_options(${name} PRIVATE -Wall -Wextra)

    if(EMSCRIPTEN)
        target_compile_definitions(${name} PRIVATE GAME_DIR="/app")
        if(shaders)
            plr_add_web_shaders(${name} MOUNT /app/shaders OUT ${CMAKE_CURRENT_BINARY_DIR}/${name}-web/shaders
                SRC ${dir}/shaders INCLUDES ${dir}/shaders FILES ${shaders})
        endif()
        set_target_properties(${name} PROPERTIES SUFFIX ".html")
        set_property(TARGET ${name} APPEND PROPERTY LINK_DEPENDS ${PLR_ENGINE_DIR}/web/shell.html)
        target_link_options(${name} PRIVATE "SHELL:--shell-file ${PLR_ENGINE_DIR}/web/shell.html")
        return()
    endif()

    target_compile_definitions(${name} PRIVATE GAME_DIR="${dir}")
    plr_add_shader_check(${name} SRC ${dir}/shaders INCLUDES ${dir}/shaders FILES ${shaders})
    plr_add_render_test(${name} APP ${name} FRAME 60 GOLDEN_DIR ${CMAKE_CURRENT_SOURCE_DIR}/tests/golden TIMEOUT 120)
    if(EXISTS ${dir}/extra.cmake) # what only this game needs
        include(${dir}/extra.cmake)
    endif()
    if(EXISTS ${dir}/tests.cpp)
        add_executable(${name}_tests ${dir}/tests.cpp)
        target_link_libraries(${name}_tests PRIVATE plr::plr box2d::box2d doctest::doctest)
        target_compile_definitions(${name}_tests PRIVATE DOCTEST_CONFIG_IMPLEMENT_WITH_MAIN)
        target_compile_options(${name}_tests PRIVATE -Wall -Wextra)
        add_test(NAME ${name}_tests COMMAND ${name}_tests)
    endif()
endfunction()

file(GLOB games RELATIVE ${CMAKE_CURRENT_SOURCE_DIR}/games CONFIGURE_DEPENDS games/*/main.cpp)
foreach(main IN LISTS games)
    get_filename_component(name ${main} DIRECTORY)
    add_game(${name})
endforeach()
