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
  ./src/engine/event_manager.cpp
  ./src/engine/command_queue.cpp
  ./src/engine/animation_system.cpp
  ./src/engine/path_system.cpp
  ./src/engine/world.cpp
  ./src/engine/entity.cpp
  ./src/engine/collision.cpp
  ./src/engine/physics.cpp
  ./src/engine/replay_recorder.cpp
  ./src/engine/time/timeline.cpp
  ./src/server/server_app.cpp
  ./src/game/scene_factory.cpp
  ./src/network/server_network.cpp
  ./src/network/zmq_context.cpp
  ./src/network/client_network.cpp
  ./src/network/peer_network.cpp
  ./src/engine/camera.cpp
  ./src/engine/memory/custom_allocator.cpp
  ./src/engine/memory/BulletPool.cpp
  ./src/game/Bullet.cpp
  ./src/game/bullet_system.cpp
)

target_link_libraries(simcore PRIVATE SDL3_image::SDL3_image SDL3::SDL3)
find_package(Threads REQUIRED)
target_link_libraries(simcore PRIVATE Threads::Threads)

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
target_include_directories(main PRIVATE ${ZMQ_INCLUDE_DIRS} ${CPPZMQ_INCLUDE_DIRS})
target_link_directories(main PRIVATE ${ZMQ_LIBRARY_DIRS})
target_link_libraries(main PRIVATE ${ZMQ_LIBRARIES})

add_executable(server_app
  ./src/server/main.cpp
  ./src/server/server_app.cpp
)

target_link_libraries(server_app PRIVATE simcore SDL3_image::SDL3_image SDL3::SDL3)
target_include_directories(server_app PRIVATE ${ZMQ_INCLUDE_DIRS} ${CPPZMQ_INCLUDE_DIRS})
target_link_directories(server_app PRIVATE ${ZMQ_LIBRARY_DIRS})
target_link_libraries(server_app PRIVATE ${ZMQ_LIBRARIES})

add_executable(discovery_server
  ./src/discovery/main.cpp
)
target_include_directories(discovery_server PRIVATE ${ZMQ_INCLUDE_DIRS} ${CPPZMQ_INCLUDE_DIRS})
target_link_directories(discovery_server PRIVATE ${ZMQ_LIBRARY_DIRS})
target_link_libraries(discovery_server PRIVATE ${ZMQ_LIBRARIES})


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
target_include_directories(client_app PRIVATE ${ZMQ_INCLUDE_DIRS} ${CPPZMQ_INCLUDE_DIRS})
target_link_directories(client_app PRIVATE ${ZMQ_LIBRARY_DIRS})
target_link_libraries(client_app PRIVATE ${ZMQ_LIBRARIES})

find_package(PkgConfig REQUIRED)
pkg_check_modules(ZMQ REQUIRED libzmq)
pkg_check_modules(CPPZMQ REQUIRED cppzmq)
target_include_directories(simcore PRIVATE ${ZMQ_INCLUDE_DIRS} ${CPPZMQ_INCLUDE_DIRS})
target_link_directories(simcore PRIVATE ${ZMQ_LIBRARY_DIRS})
target_link_libraries(simcore PRIVATE ${ZMQ_LIBRARIES})
target_compile_definitions(simcore PRIVATE ${ZMQ_CFLAGS_OTHER} ${CPPZMQ_CFLAGS_OTHER})
