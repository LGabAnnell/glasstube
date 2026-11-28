cmake_minimum_required(VERSION 3.25)
project(glasstube VERSION 0.2.3 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_AUTOMOC ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON) # for clang-tidy and editors
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_BINARY_DIR}/bin)
if(NOT CMAKE_BUILD_TYPE)
  set(CMAKE_BUILD_TYPE RelWithDebInfo)
endif()

option(GLASSTUBE_TESTS "Build the test programs" ON) # packages turn this off
set(GLASSTUBE_QT Widgets OpenGLWidgets Network DBus)
if(GLASSTUBE_TESTS)
  list(APPEND GLASSTUBE_QT Test)
endif()
find_package(Qt6 6.8 REQUIRED COMPONENTS ${GLASSTUBE_QT})
find_package(KF6WindowSystem REQUIRED)
find_package(KF6Config REQUIRED)
find_package(PkgConfig REQUIRED)
pkg_check_modules(MPV REQUIRED IMPORTED_TARGET mpv)

file(GLOB_RECURSE CORE CONFIGURE_DEPENDS src/*.cpp src/*.h)
list(REMOVE_ITEM CORE ${CMAKE_SOURCE_DIR}/src/app/main.cpp)
add_library(glasstube_core STATIC ${CORE})
target_include_directories(glasstube_core PUBLIC src)
set(GLASSTUBE_APP_ID "glasstube" CACHE STRING "The desktop entry's name; packages use io.github.musabalbahry.GlassTube")
target_compile_definitions(glasstube_core PUBLIC QT_NO_KEYWORDS GLASSTUBE_APP_ID="${GLASSTUBE_APP_ID}" GLASSTUBE_ENGINE_PATH="${CMAKE_SOURCE_DIR}/engine/run.sh"
  GLASSTUBE_WORKER_PATH="${CMAKE_SOURCE_DIR}/src/youtube/resolver_worker.py" GLASSTUBE_FONTS_PATH="${CMAKE_SOURCE_DIR}/data/fonts")
target_compile_options(glasstube_core PUBLIC -Wall -Wextra)
target_link_libraries(glasstube_core PUBLIC
  Qt6::Widgets Qt6::OpenGLWidgets Qt6::Network Qt6::DBus KF6::WindowSystem KF6::ConfigCore PkgConfig::MPV)

add_executable(glasstube src/app/main.cpp)
target_link_libraries(glasstube PRIVATE glasstube_core)

# CLion builds this target before Run. Keep sample-only builds usable when the
# separately installed engine prerequisites are absent.
option(GLASSTUBE_BUILD_ENGINE "Build the SmartTube engine with the application when its prerequisites are available" ON)
if(GLASSTUBE_BUILD_ENGINE)
  if(DEFINED ENV{ANDROID_HOME} AND NOT "$ENV{ANDROID_HOME}" STREQUAL "")
    set(GLASSTUBE_ANDROID_SDK "$ENV{ANDROID_HOME}")
  else()
    set(GLASSTUBE_ANDROID_SDK "$ENV{HOME}/Android/Sdk")
  endif()
  find_program(GLASSTUBE_GRADLE gradle)
  file(GLOB GLASSTUBE_CACHED_GRADLE "$ENV{HOME}/.gradle/wrapper/dists/gradle-8.1*/*/gradle-*/bin/gradle")
  if(GLASSTUBE_GRADLE AND NOT GLASSTUBE_CACHED_GRADLE)
    execute_process(COMMAND "${GLASSTUBE_GRADLE}" --version OUTPUT_VARIABLE GLASSTUBE_GRADLE_VERSION ERROR_QUIET)
    if(NOT GLASSTUBE_GRADLE_VERSION MATCHES "Gradle 8\\.")
      set(GLASSTUBE_GRADLE "")
    endif()
  endif()
  if(EXISTS "${CMAKE_SOURCE_DIR}/engine/upstream/SharedModules/constants.gradle"
      AND EXISTS "${CMAKE_SOURCE_DIR}/engine/upstream/MediaServiceCore/youtubeapi"
      AND EXISTS "${GLASSTUBE_ANDROID_SDK}/platforms/android-35/android.jar"
      AND (GLASSTUBE_GRADLE OR GLASSTUBE_CACHED_GRADLE))
    add_custom_target(glasstube_engine
      COMMAND "${CMAKE_SOURCE_DIR}/engine/build.sh"
      WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}"
      COMMENT "Building the SmartTube engine")
    add_dependencies(glasstube glasstube_engine)
  else()
    message(WARNING "SmartTube engine prerequisites are missing. Initialize the git submodules, install Gradle 8 and Android SDK platform 35, then reload CMake. See docs/building.md. The app can still run in sample mode.")
  endif()
endif()

if(GLASSTUBE_TESTS)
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
endif()

# Installing (packages): the program, the engine, yt-dlp's worker, the caption fonts and the desktop files.
# The engine must be built first (engine/build.sh); Google's android.jar is never installed.
include(GNUInstallDirs)
install(TARGETS glasstube RUNTIME DESTINATION ${CMAKE_INSTALL_BINDIR})
set(GLASSTUBE_SHARE ${CMAKE_INSTALL_DATADIR}/glasstube)
install(PROGRAMS engine/run.sh DESTINATION ${GLASSTUBE_SHARE}/engine)
install(DIRECTORY engine/build/dist/ DESTINATION ${GLASSTUBE_SHARE}/engine PATTERN "zz-android.jar" EXCLUDE)
install(FILES src/youtube/resolver_worker.py DESTINATION ${GLASSTUBE_SHARE})
install(DIRECTORY data/fonts/ DESTINATION ${GLASSTUBE_SHARE}/fonts)
configure_file(packaging/glasstube.desktop.in ${GLASSTUBE_APP_ID}.desktop @ONLY)
configure_file(packaging/glasstube.metainfo.xml.in ${GLASSTUBE_APP_ID}.metainfo.xml @ONLY)
install(FILES ${CMAKE_BINARY_DIR}/${GLASSTUBE_APP_ID}.desktop DESTINATION ${CMAKE_INSTALL_DATADIR}/applications)
install(FILES ${CMAKE_BINARY_DIR}/${GLASSTUBE_APP_ID}.metainfo.xml DESTINATION ${CMAKE_INSTALL_DATADIR}/metainfo)
install(FILES packaging/glasstube.svg DESTINATION ${CMAKE_INSTALL_DATADIR}/icons/hicolor/scalable/apps RENAME ${GLASSTUBE_APP_ID}.svg)
install(FILES LICENSE NOTICE.md DESTINATION ${CMAKE_INSTALL_DATADIR}/doc/glasstube)
