cmake_minimum_required(VERSION 3.24)

project(xPlay)

# Default build is Release
if(NOT CMAKE_BUILD_TYPE AND NOT CMAKE_CONFIGURATION_TYPES)
  message(STATUS "Setting build type to 'Release' as none was specified.")
  set(CMAKE_BUILD_TYPE "Release" CACHE STRING "Choose the type of build." FORCE)
endif()

set(CMAKE_POLICY_DEFAULT_CMP0167 NEW)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTORCC ON)
set(CMAKE_AUTOUIC ON)
#set(CMAKE_VERBOSE_MAKEFILE ON)
set(CMAKE_INCLUDE_CURRENT_DIR ON)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Default flags for all builds.
set(CMAKE_CXX_FLAGS "-Wall -Wextra -pthread -pedantic")
# Additional flags for 'Debug' build.
set(CMAKE_CXX_FLAGS_DEBUG "-ggdb -fno-omit-frame-pointer -DXPLAY_APP_NAME=\\\"xPlayDebug\\\"")
# Additional flags for 'Release' build.
set(CMAKE_CXX_FLAGS_RELEASE "-O2 -DQT_NO_DEBUG_OUTPUT -DXPLAY_APP_NAME=\\\"xPlay\\\"")
set(CMAKE_MODULE_PATH ${PROJECT_SOURCE_DIR})

option(USE_STREAMING "Enable the streaming view in xPlay" ON)
option(USE_TESTS "Build the tests for xPlay instead of the application" OFF)
configure_file(xPlayerConfig.h.in xPlayerConfig.h)

set(OpenGL_GL_PREFERENCE GLVND)

find_package(Qt6 COMPONENTS Widgets DBus REQUIRED)
find_package(Qt6Multimedia REQUIRED)
find_package(Qt6MultimediaWidgets REQUIRED)
find_package(Qt6OpenGL REQUIRED)
find_package(Qt6OpenGLWidgets REQUIRED)
find_package(Qt6WebEngineWidgets REQUIRED)
find_package(Qt6Test REQUIRED)
find_package(boost_system REQUIRED)
find_package(SQLite3)
find_package(CURL)
find_package(OpenGL REQUIRED)
find_package(PkgConfig REQUIRED)

pkg_check_modules(PUGIXML pugixml REQUIRED)
set(CMAKE_REQUIRED_INCLUDES "${PUGIXML_INCLUDE_DIRS}")
set(CMAKE_REQUIRED_CFLAGS "${PUGIXML_CFLAGS}")
set(CMAKE_REQUIRED_LIBRARIES "${PUGIXML_LIBRARIES}")
pkg_check_modules(TAGLIB taglib REQUIRED)

set(CMAKE_REQUIRED_INCLUDES "${TAGLIB_INCLUDE_DIRS}")
set(CMAKE_REQUIRED_CFLAGS "${TAGLIB_CFLAGS}")
set(CMAKE_REQUIRED_LIBRARIES "${TAGLIB_LIBRARIES}")

pkg_check_modules(PALIB libpulse REQUIRED)
set(CMAKE_REQUIRED_INCLUDES "${PALIB_INCLUDE_DIRS}")
set(CMAKE_REQUIRED_CFLAGS "${PALIB_CFLAGS}")
set(CMAKE_REQUIRED_LIBRARIES "${PALIB_LIBRARIES}")

pkg_check_modules(MPV mpv REQUIRED)
set(CMAKE_REQUIRED_INCLUDES "${MPV_INCLUDE_DIRS}")
set(CMAKE_REQUIRED_CFLAGS "${MPV_CFLAGS}")
set(CMAKE_REQUIRED_LIBRARIES "${MPV_LIBRARIES}")

pkg_check_modules(GSTREAMER gstreamer-1.0 REQUIRED)
pkg_check_modules(GSTREAMER_AUDIO gstreamer-audio-1.0 REQUIRED)
pkg_check_modules(GSTREAMER_PBUTILS gstreamer-pbutils-1.0 REQUIRED)

# projectM: the visualization requires projectM 4. First check for a system
# installation; if none is available, build the bundled source in third_party.
# The bundled source is cloned automatically when missing.
find_path(PROJECTM4_INCLUDE_DIR projectM-4/projectM.h)
find_library(PROJECTM4_LIBRARY NAMES projectM)
if(PROJECTM4_INCLUDE_DIR AND PROJECTM4_LIBRARY)
    message(STATUS "Using system-installed projectM 4: ${PROJECTM4_LIBRARY}")
    set(PROJECTM4_TARGET "")
else()
    message(STATUS "projectM 4 not found. Building the bundled source in third_party/projectM-4.")
    set(PROJECTM4_SOURCE_DIR ${PROJECT_SOURCE_DIR}/third_party/projectM-4)
    set(PROJECTM4_SOURCE_URL "https://github.com/projectM-visualizer/projectm.git")
    # Pin the bundled projectM source to a master revision that provides the
    # custom-FBO rendering API used by xPlay and generates version macros
    # correctly when projectM is included as a subdirectory.
    set(PROJECTM4_SOURCE_REVISION "666e06826a44817cf593e86b6a18e9b66394a566")
    if(NOT EXISTS ${PROJECTM4_SOURCE_DIR}/CMakeLists.txt)
        message(STATUS "Cloning projectM source (${PROJECTM4_SOURCE_REVISION}) from ${PROJECTM4_SOURCE_URL} ...")
        execute_process(
                COMMAND git clone --no-checkout --depth 1 ${PROJECTM4_SOURCE_URL} ${PROJECTM4_SOURCE_DIR}
                RESULT_VARIABLE PROJECTM4_CLONE_RESULT
                OUTPUT_QUIET ERROR_QUIET)
        if(NOT PROJECTM4_CLONE_RESULT EQUAL 0)
            message(FATAL_ERROR "Failed to clone projectM source into ${PROJECTM4_SOURCE_DIR}. Please clone it manually.")
        endif()
    endif()
    # Check out the pinned revision even when an older release clone already
    # exists. Do not overwrite local changes in the dependency checkout.
    execute_process(
            COMMAND git -C ${PROJECTM4_SOURCE_DIR} rev-parse HEAD
            RESULT_VARIABLE PROJECTM4_REVISION_RESULT
            OUTPUT_VARIABLE PROJECTM4_CURRENT_REVISION
            OUTPUT_STRIP_TRAILING_WHITESPACE
            ERROR_QUIET)
    if(NOT PROJECTM4_REVISION_RESULT EQUAL 0)
        message(FATAL_ERROR "The projectM source directory is not a Git checkout: ${PROJECTM4_SOURCE_DIR}")
    endif()
    if(NOT PROJECTM4_CURRENT_REVISION STREQUAL PROJECTM4_SOURCE_REVISION)
        execute_process(
                COMMAND git -C ${PROJECTM4_SOURCE_DIR} diff --quiet
                RESULT_VARIABLE PROJECTM4_DIFF_RESULT)
        execute_process(
                COMMAND git -C ${PROJECTM4_SOURCE_DIR} diff --cached --quiet
                RESULT_VARIABLE PROJECTM4_CACHED_DIFF_RESULT)
        if(NOT PROJECTM4_DIFF_RESULT EQUAL 0 OR NOT PROJECTM4_CACHED_DIFF_RESULT EQUAL 0)
            message(FATAL_ERROR "The projectM source checkout has local changes; commit or stash them before updating it.")
        endif()
        execute_process(
                COMMAND git -C ${PROJECTM4_SOURCE_DIR} fetch --depth 1 origin ${PROJECTM4_SOURCE_REVISION}
                RESULT_VARIABLE PROJECTM4_FETCH_RESULT
                OUTPUT_QUIET ERROR_QUIET)
        if(NOT PROJECTM4_FETCH_RESULT EQUAL 0)
            message(FATAL_ERROR "Failed to fetch the pinned projectM revision ${PROJECTM4_SOURCE_REVISION}.")
        endif()
        execute_process(
                COMMAND git -C ${PROJECTM4_SOURCE_DIR} checkout --detach FETCH_HEAD
                RESULT_VARIABLE PROJECTM4_CHECKOUT_RESULT
                OUTPUT_QUIET ERROR_QUIET)
        if(NOT PROJECTM4_CHECKOUT_RESULT EQUAL 0)
            message(FATAL_ERROR "Failed to check out projectM revision ${PROJECTM4_SOURCE_REVISION}.")
        endif()
    endif()
    # Ensure the bundled submodules are checked out.
    if(EXISTS ${PROJECTM4_SOURCE_DIR}/.gitmodules)
        execute_process(
                COMMAND git submodule update --init --recursive
                WORKING_DIRECTORY ${PROJECTM4_SOURCE_DIR}
                OUTPUT_QUIET ERROR_QUIET)
    endif()
    # Build projectM statically as part of this project. Only the C API and the
    # core library are needed; installation, tests and optional UIs are disabled.
    # This avoids a runtime dependency on a bundled shared library.
    set(ENABLE_INSTALL OFF CACHE BOOL "" FORCE)
    set(ENABLE_PLAYLIST OFF CACHE BOOL "" FORCE)
    set(ENABLE_SDL_UI OFF CACHE BOOL "" FORCE)
    set(ENABLE_CXX_INTERFACE OFF CACHE BOOL "" FORCE)
    set(BUILD_TESTING OFF CACHE BOOL "" FORCE)
    set(BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE)
    add_subdirectory(${PROJECTM4_SOURCE_DIR} ${PROJECT_BINARY_DIR}/projectM-4 EXCLUDE_FROM_ALL)
    set(PROJECTM4_TARGET projectM)
endif()

set(QT_USE_QTMULTIMEDIA TRUE)
set(QT_USE_QTMULTIMEDIAWIDGETS TRUE)

include_directories(${PROJECT_SOURCE_DIR})
include_directories(${SQLITE3_INCLUDE_DIRS})

add_definitions(${PUGIXML_CFLAGS})
add_definitions(${TAGLIB_CFLAGS})
add_definitions(${PALIB_CFLAGS})
add_definitions(${MPV_CFLAGS})
add_definitions(${GSTREAMER_CFLAGS})
add_definitions(${GSTREAMER_AUDIO_CFLAGS})
add_definitions(${GSTREAMER_PBUTILS_CFLAGS})

set(xPlay_sources
        xMusicLibraryEntry.cpp
        xMusicLibraryArtistEntry.cpp
        xMusicLibraryAlbumEntry.cpp
        xMusicLibraryTrackEntry.cpp
        xMusicLibrary.cpp
        xMusicLibraryFilter.cpp
        xMovieLibraryEntry.cpp
        xMovieLibrary.cpp
        xPlayerConfig.h.in
        xPlayerUI.cpp
        xPlayerConfiguration.cpp
        xPlayerDatabase.cpp
        xMusicPlayer.cpp
        xMusicPlayerLocal.cpp
        xMusicPlayerRemote.cpp
        xMusicPlayerProxy.cpp
        xMoviePlayer.cpp
        xPlayerArtistInfo.cpp
        xPlayerConfigurationDialog.cpp
        xPlayerPlaylistDialog.cpp
        xPlayerTagsDialog.cpp
        xPlayerListWidgetItem.cpp
        xPlayerListWidget.cpp
        xPlayerMusicSearchWidget.cpp
        xPlayerMusicWidget.cpp
        xPlayerVolumeWidget.cpp
        xPlayerSliderWidget.cpp
        xPlayerBalanceWidget.cpp
        xPlayerVideoAdjustWidget.cpp
        xPlayerControlButtonWidget.cpp
        xPlayerPulseAudioControls.cpp
        xPlayerBluOSControl.cpp
        xPlayerRotelControls.cpp
        xPlayerRotelWidget.cpp
        xPlayerMovieWidget.cpp
        xPlayerMusicArtistSelectorWidget.cpp
        xPlayerMusicAlbumSelectorWidget.cpp
        xPlayerMusicLibraryWidget.cpp
        xMainMusicWidget.cpp
        xMainMovieWidget.cpp
        xMainStreamingWidget.cpp
        xMainMobileSyncWidget.cpp
        xPlayerVisualizationWidget.cpp
        xApplication.cpp
        xPlayerDBus.cpp)

set(xPlay_libraries
        Qt6::WebEngineWidgets Qt6::Widgets Qt6::Multimedia Qt6::MultimediaWidgets Qt6::OpenGLWidgets Qt6::DBus
        sqlite3
        ${TAGLIB_LIBRARIES}
        Boost::system
        OpenGL::GL
        curl
        ${PUGIXML_LIBRARIES}
        ${PALIB_LIBRARIES} pulse-simple
        ${MPV_LIBRARIES}
        ${GSTREAMER_LIBRARIES}
        ${GSTREAMER_AUDIO_LIBRARIES}
        ${GSTREAMER_PBUTILS_LIBRARIES})

if (USE_TESTS)
    add_executable(test_xPlay
            ${xPlay_sources}
            tests/test_xMusicLibraryTrackName.cpp
            tests/test_xMusicLibraryEntry.cpp
            tests/test_xMusicLibrary.cpp
            tests/test_xMovieLibrary.cpp
            tests/test_xPlayerRotelControls.cpp
            tests/test_xMusicPlayerLocalTap.cpp
            tests/test_xPlay.cpp)
    target_link_libraries(test_xPlay PUBLIC Qt6::Test ${xPlay_libraries})
    # Link projectM 4. When built from the bundled source, link against the
    # projectM target; otherwise link against the system installation.
    if(PROJECTM4_TARGET)
        target_link_libraries(test_xPlay PUBLIC ${PROJECTM4_TARGET})
    else()
        target_link_libraries(test_xPlay PUBLIC ${PROJECTM4_LIBRARY})
        target_include_directories(test_xPlay PUBLIC ${PROJECTM4_INCLUDE_DIR})
    endif()
else()
    add_executable(xPlay
            ${xPlay_sources}
            xPlay.cpp
            xPlay.qrc
            )
    target_link_libraries(xPlay PUBLIC ${xPlay_libraries})
    # Link projectM 4. When built from the bundled source, link against the
    # projectM target; otherwise link against the system installation.
    if(PROJECTM4_TARGET)
        target_link_libraries(xPlay PUBLIC ${PROJECTM4_TARGET})
    else()
        target_link_libraries(xPlay PUBLIC ${PROJECTM4_LIBRARY})
        target_include_directories(xPlay PUBLIC ${PROJECTM4_INCLUDE_DIR})
    endif()
    target_include_directories(xPlay PUBLIC "${PROJECT_BINARY_DIR}")
    install(TARGETS ${PROJECT_NAME} DESTINATION ${CMAKE_INSTALL_BINDIR})
endif()

