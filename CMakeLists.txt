cmake_minimum_required(VERSION 3.16)
project(digitduel CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Release)
endif()

find_package(Threads REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED IMPORTED_TARGET sdl2)
pkg_check_modules(SDL2_TTF REQUIRED IMPORTED_TARGET SDL2_ttf)

# The model, without any graphics
add_library(model STATIC
    src/model/handwriting.cpp
    src/model/ink.cpp
    src/model/mistakes.cpp
    src/model/mnist.cpp
    src/model/network.cpp
    src/model/reader.cpp
    src/model/samples.cpp
    src/model/tracing.cpp
    src/model/trainer.cpp
)
target_include_directories(model PUBLIC src)
target_link_libraries(model PUBLIC Threads::Threads)
# Lets the compiler add up numbers in any order, which makes the network much faster
set_source_files_properties(src/model/network.cpp PROPERTIES COMPILE_OPTIONS "-O3;-fassociative-math;-fno-signed-zeros;-fno-trapping-math")

# The rules of the game, also without graphics
add_library(rules STATIC
    src/game/duel.cpp
)
target_link_libraries(rules PUBLIC model)

# The agent that learns to draw
add_library(agent STATIC
    src/agent/artist.cpp
    src/agent/pen.cpp
    src/agent/studio.cpp
    src/agent/tactics.cpp
)
target_link_libraries(agent PUBLIC model)

add_executable(digitduel
    src/main.cpp
    src/ui/app.cpp
    src/ui/duelscreen.cpp
    src/ui/menu.cpp
    src/ui/mistakesscreen.cpp
    src/ui/painter.cpp
    src/ui/practicescreen.cpp
    src/ui/trainingscreen.cpp
    src/ui/widgets.cpp
)
target_link_libraries(digitduel PRIVATE rules agent PkgConfig::SDL2 PkgConfig::SDL2_TTF)
target_compile_definitions(digitduel PRIVATE DIGITDUEL_ASSETS="${CMAKE_CURRENT_SOURCE_DIR}/assets")

# Only needed to train the model again
add_executable(train_digits tools/train.cpp)
target_link_libraries(train_digits PRIVATE model)

# --- Tests: cmake --build build && ctest --test-dir build --output-on-failure ---
enable_testing()
add_executable(test_model tests/test_model.cpp)
target_link_libraries(test_model PRIVATE model)
add_test(NAME model COMMAND test_model ${CMAKE_CURRENT_SOURCE_DIR}/assets)
add_executable(test_game tests/test_game.cpp)
target_link_libraries(test_game PRIVATE rules)
add_test(NAME game COMMAND test_game)
add_executable(test_agent tests/test_agent.cpp)
target_link_libraries(test_agent PRIVATE agent)
add_test(NAME agent COMMAND test_agent ${CMAKE_CURRENT_SOURCE_DIR}/assets)
