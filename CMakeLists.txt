cmake_minimum_required(VERSION 3.25)
project(glasstube VERSION 0.1 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for clang-tidy and editors
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

find_package(Qt6 6.8 REQUIRED COMPONENTS Widgets OpenGLWidgets Network DBus Test)
find_package(KF6WindowSystem REQUIRED)
find_package(KF6Config REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

file(GLOB_RECURSE CORE CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM CORE ${CMAKE_SOURCE_DIR}/src/app/main.cpp)
add_library(glasstube_core STATIC ${CORE})
target_include_directories(glasstube_core PUBLIC src)
target_compile_definitions(glasstube_core PUBLIC QT_NO_KEYWORDS GLASSTUBE_ENGINE_PATH="${CMAKE_SOURCE_DIR}/engine/run.sh"
  GLASSTUBE_WORKER_PATH="${CMAKE_SOURCE_DIR}/src/youtube/resolver_worker.py" GLASSTUBE_FONTS_PATH="${CMAKE_SOURCE_DIR}/data/fonts")
# The SmartTube engine is built separately: engine/build.sh
target_compile_options(glasstube_core PUBLIC -Wall -Wextra)
target_link_libraries(glasstube_core PUBLIC
  Qt6::Widgets Qt6::OpenGLWidgets Qt6::Network Qt6::DBus KF6::WindowSystem KF6::ConfigCore PkgConfig::MPV)

add_executable(glasstube src/app/main.cpp)
target_link_libraries(glasstube PRIVATE glasstube_core)

# Test programs share fakes and helpers from tests/support.
include_directories(tests)

add_executable(player_test tests/player_test.cpp)
target_link_libraries(player_test PRIVATE glasstube_core Qt6::Test)

add_executable(engine_test tests/engine_test.cpp)
target_link_libraries(engine_test PRIVATE glasstube_core Qt6::Test)

add_executable(layout_test tests/layout_test.cpp)
target_link_libraries(layout_test PRIVATE glasstube_core Qt6::Test)

add_executable(motion_test tests/motion_test.cpp)
target_link_libraries(motion_test PRIVATE glasstube_core Qt6::Test)

add_executable(captions_test tests/captions_test.cpp)
target_link_libraries(captions_test PRIVATE glasstube_core Qt6::Test)

add_executable(features_test tests/features_test.cpp tests/support/FakeDesktop.h tests/support/FakeSponsorBlock.h)
target_link_libraries(features_test PRIVATE glasstube_core Qt6::Test)

# The scenes recorded for the showcase (tools/showcase/scene.sh); built only when asked for.
add_executable(showcase EXCLUDE_FROM_ALL tools/showcase/showcase.cpp)
target_link_libraries(showcase PRIVATE glasstube_core Qt6::Test)

# ctest --test-dir build -LE network  every test that needs no network (each in a hidden KWin)
# ctest --test-dir build -L network   the tests that also talk to YouTube
enable_testing()
foreach(t player_test features_test layout_test motion_test)
  add_test(NAME ${t} COMMAND ${CMAKE_SOURCE_DIR}/tests/run.sh ${t})
  set_tests_properties(${t} PROPERTIES ENVIRONMENT "BUILD=${CMAKE_BINARY_DIR}" LABELS "ui")
endforeach()
add_test(NAME captions_test COMMAND captions_test)
set_tests_properties(captions_test PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen" LABELS "unit")
add_test(NAME engine_test COMMAND ${CMAKE_SOURCE_DIR}/tests/run.sh engine_test)
set_tests_properties(engine_test PROPERTIES ENVIRONMENT "BUILD=${CMAKE_BINARY_DIR};GLASSTUBE_NET=1" LABELS "network")
