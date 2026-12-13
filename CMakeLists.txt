cmake_minimum_required(VERSION 3.20)
project(TM3PC LANGUAGES CXX)
set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
find_package(SDL3 3.2 REQUIRED CONFIG)
find_package(glm REQUIRED CONFIG)
find_package(OpenSSL REQUIRED COMPONENTS Crypto)
find_package(PkgConfig REQUIRED)
pkg_check_modules(EPOXY REQUIRED IMPORTED_TARGET epoxy)
add_library(tm3core
  src/assets/disc.cpp
  src/assets/effects.cpp
  src/assets/placements.cpp
  src/assets/navigation.cpp
  src/assets/scene.cpp
  src/assets/car.cpp
  src/assets/terrain.cpp
  src/assets/vab.cpp
  src/audio/effects.cpp
  src/audio/music.cpp
  src/audio/spatial.cpp
  src/audio/voices.cpp
  src/game/ai/pursuit.cpp
  src/game/ai/navigation.cpp
  src/game/ai/targets.cpp
  src/game/ai/actions.cpp
  src/game/battle/aim.cpp
  src/game/battle/arcs.cpp
  src/game/battle/beams.cpp
  src/game/battle/combat.cpp
  src/game/battle/commands.cpp
  src/game/battle/contact.cpp
  src/game/battle/debris.cpp
  src/game/battle/detonation.cpp
  src/game/battle/ground.cpp
  src/game/battle/fixed.cpp
  src/game/battle/flight.cpp
  src/game/battle/projectiles.cpp
  src/game/battle/projectile_contact.cpp
  src/game/battle/ricochet.cpp
  src/game/battle/rings.cpp
  src/game/battle/fire.cpp
  src/game/battle/spray.cpp
  src/game/battle/feedback.cpp
  src/game/battle/particles.cpp
  src/game/battle/specials.cpp
  src/game/battle/streams.cpp
  src/game/battle/vortex.cpp
  src/game/battle/match.cpp
  src/game/battle/impact.cpp
  src/game/battle/hits.cpp
  src/game/camera.cpp
  src/game/collision.cpp
  src/game/physics/map_trace.cpp
  src/game/drive.cpp
  src/game/physics/response.cpp
  src/game/inventory.cpp
  src/game/vitals.cpp
  src/game/pickups.cpp
  src/game/suspension.cpp
  src/game/transmission.cpp
  src/input/input.cpp
  src/input/rumble.cpp
)
target_include_directories(tm3core PUBLIC src)
target_link_libraries(tm3core PUBLIC glm::glm SDL3::SDL3 PRIVATE OpenSSL::Crypto)
add_library(tm3render
  src/render/renderer.cpp
  src/render/hud.cpp
  src/render/effects.cpp
  src/render/projectiles.cpp
  src/render/specials.cpp
)
target_link_libraries(tm3render PUBLIC tm3core PRIVATE PkgConfig::EPOXY)
add_executable(tm3 src/app/main.cpp src/app/check.cpp src/app/run.cpp)
target_link_libraries(tm3 PRIVATE tm3render)
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
  target_compile_options(tm3core PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(tm3render PRIVATE -Wall -Wextra -Wpedantic)
  target_compile_options(tm3 PRIVATE -Wall -Wextra -Wpedantic)
endif()
include(CTest)
if(BUILD_TESTING)
  add_executable(tm3_tests
    tests/tests.cpp
    tests/audio.cpp
    tests/aim.cpp
    tests/launcher.cpp
    tests/flight.cpp
    tests/bursts.cpp
    tests/map_trace.cpp
    tests/response.cpp
    tests/navigation.cpp
    tests/combat.cpp
    tests/contact.cpp
    tests/commands.cpp
    tests/actions.cpp
    tests/arcs.cpp
    tests/beams.cpp
    tests/rings.cpp
    tests/projectile_contact.cpp
    tests/projectile_render.cpp
    tests/rumble.cpp
    tests/rain.cpp
    tests/fire.cpp
    tests/standard.cpp
    tests/specials.cpp
    tests/streams.cpp
    tests/game.cpp
    tests/input.cpp
    tests/match.cpp
    tests/inventory.cpp
    tests/suspension.cpp
  )
  target_link_libraries(tm3_tests PRIVATE tm3render)
  add_test(NAME unit COMMAND tm3_tests)
  add_test(NAME media COMMAND tm3 --check)
  add_executable(tm3_replay tests/replay.cpp)
  target_link_libraries(tm3_replay PRIVATE tm3render)
  add_test(NAME hollywood COMMAND tm3_replay)
  add_executable(tm3_arsenal tests/arsenal.cpp tests/billboard_depth.cpp)
  target_link_libraries(tm3_arsenal PRIVATE tm3render PkgConfig::EPOXY)
  add_test(NAME arsenal COMMAND tm3_arsenal)
  set_tests_properties(media hollywood arsenal PROPERTIES SKIP_RETURN_CODE 2 WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")
endif()
