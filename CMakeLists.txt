cmake_minimum_required(VERSION 3.20)
project(FeelingLoopy LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# find_package(SDL3 REQUIRED)
# find_package(SDL3_image REQUIRED)

add_subdirectory(vendored/SDL EXCLUDE_FROM_ALL)
add_subdirectory(vendored/SDL_image EXCLUDE_FROM_ALL)

add_library(simcore
  ./src/engine/simulation.cpp
  ./src/engine/event_bus.cpp
  ./src/engine/command_queue.cpp
  ./src/engine/animation_system.cpp
  ./src/engine/path_system.cpp
  ./src/engine/world.cpp
  ./src/engine/entity.cpp
  ./src/engine/collision.cpp
  ./src/engine/physics.cpp
  ./src/engine/time/timeline.cpp
  ./src/server/server_app.cpp
  ./src/game/scene_factory.cpp
)

target_link_libraries(simcore PRIVATE SDL3_image::SDL3_image SDL3::SDL3)

add_executable(main
  ./src/main.cpp
  ./src/engine/engine.cpp
  ./src/engine/scaling.cpp
  ./src/engine/render_system.cpp
  ./src/client/client_app.cpp
  ./src/input.cpp
  ./src/input_handler.cpp
)

target_link_libraries(main PRIVATE simcore SDL3_image::SDL3_image SDL3::SDL3)

add_executable(server_app
  ./src/server/main.cpp
  ./src/server/server_app.cpp
)

target_link_libraries(server_app PRIVATE simcore SDL3_image::SDL3_image SDL3::SDL3)

add_executable(client_app
  ./src/client/main.cpp
  ./src/client/client_app.cpp
  ./src/engine/engine.cpp
  ./src/engine/scaling.cpp
  ./src/engine/render_system.cpp
  ./src/input.cpp
  ./src/input_handler.cpp
)

target_link_libraries(client_app PRIVATE simcore SDL3_image::SDL3_image SDL3::SDL3)
