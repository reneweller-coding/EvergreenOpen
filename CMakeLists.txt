# EVERGREEN OPEN -- an arcade golf game: three-click swing, stylized parkland courses, easy to pick up, hard to master.
# C++20 on raylib, for Windows and Linux (Steam Deck), later Android. Scaffold taken over from the winter sports game.
cmake_minimum_required( VERSION 3.22 )   # 3.22: Ubuntu 22.04, the Steam Deck's build box

# raylib 5.5 and its GLFW still ask for old CMake versions; CMake 4 refuses those without this floor. The static
# runtime must reach raylib too, whose cmake_minimum_required leaves CMP0091 unset.
set( CMAKE_POLICY_VERSION_MINIMUM 3.5 )
set( CMAKE_POLICY_DEFAULT_CMP0091 NEW )
set( CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>" )

project( Evergreen VERSION 0.9.1 LANGUAGES C CXX )

set( CMAKE_CXX_STANDARD 20 )
set( CMAKE_CXX_STANDARD_REQUIRED ON )
set( CMAKE_CXX_EXTENSIONS OFF )

set( EVERGREEN_BIN_DIR "" CACHE PATH "where the game is copied after each build (bin/<preset>)" )
option( EVERGREEN_GLES "raylib on OpenGL ES 3.0 and the shaders as GLSL ES 3.00 (always on for Android; on the desktop through EGL, e.g. Mesa)" OFF )
if( ANDROID )
    # The NDK toolchain file sets ANDROID: raylib's Android platform (native activity, EGL, asset manager).
    set( PLATFORM "Android" CACHE STRING "" FORCE )
    set( EVERGREEN_GLES ON )
endif()
if( EVERGREEN_GLES )
    set( OPENGL_VERSION "ES 3.0" CACHE STRING "" FORCE )
endif()

include( FetchContent )
set( BUILD_EXAMPLES OFF CACHE BOOL "" FORCE )
set( BUILD_GAMES OFF CACHE BOOL "" FORCE )
set( BUILD_SHARED_LIBS OFF CACHE BOOL "" FORCE )
# raylib 5.5's sources travel with the game in third_party/raylib, so a build needs no network.
if( NOT EXISTS ${CMAKE_SOURCE_DIR}/third_party/raylib/CMakeLists.txt )
    message( FATAL_ERROR "third_party/raylib is missing (raylib 5.5 sources)" )
endif()
set( FETCHCONTENT_SOURCE_DIR_RAYLIB ${CMAKE_SOURCE_DIR}/third_party/raylib )
FetchContent_Declare( raylib URL https://github.com/raysan5/raylib/archive/refs/tags/5.5.tar.gz )
FetchContent_MakeAvailable( raylib )

# The font is built into the program as a byte array, so the game stays one file.
set( EVERGREEN_ASSETS ${CMAKE_SOURCE_DIR}/assets/fonts/Barlow-Regular.ttf )
set( EVERGREEN_EMBEDDED ${CMAKE_BINARY_DIR}/generated/EmbeddedAssets.cpp )
add_custom_command( OUTPUT ${EVERGREEN_EMBEDDED}
    COMMAND ${CMAKE_COMMAND} -DOUT=${EVERGREEN_EMBEDDED} "-DFILES=${EVERGREEN_ASSETS}" -P ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    DEPENDS ${EVERGREEN_ASSETS} ${CMAKE_SOURCE_DIR}/cmake/Embed.cmake
    COMMENT "Embedding assets" VERBATIM )

function( evergreen_options target )
    if( MSVC )
        target_compile_options( ${target} PRIVATE /W4 /permissive- /utf-8 /wd4244 /wd4267 /wd4305 /MP )
        target_compile_definitions( ${target} PRIVATE _CRT_SECURE_NO_WARNINGS )
    else()
        # -g1: the calls' names and lines for tools/crash_lines.py; the packages' program is stripped.
        target_compile_options( ${target} PRIVATE -Wall -Wextra -Wno-missing-field-initializers $<$<CONFIG:Release>:-g1> )
    endif()
endfunction()

# Everything but main() is an OBJECT library: every object file reaches the program, so the self-registering
# registries (courses in src/Holes_*.cpp, characters, game modes, HUD elements, sim suites) need no central list. A
# STATIC library would let the linker drop a file that nothing names.
file( GLOB EVERGREEN_SOURCES CONFIGURE_DEPENDS ${CMAKE_SOURCE_DIR}/src/*.cpp ${CMAKE_SOURCE_DIR}/src/*.h )
list( FILTER EVERGREEN_SOURCES EXCLUDE REGEX ".*/main\\.cpp$" )
add_library( evergreen_core OBJECT ${EVERGREEN_SOURCES} ${EVERGREEN_EMBEDDED} )
target_include_directories( evergreen_core PUBLIC ${CMAKE_SOURCE_DIR}/src )
set_target_properties( evergreen_core PROPERTIES POSITION_INDEPENDENT_CODE ON )
if( EVERGREEN_GLES )
    target_compile_definitions( evergreen_core PUBLIC EVERGREEN_GLES )
endif()
if( ANDROID )
    target_include_directories( evergreen_core PRIVATE ${ANDROID_NDK}/sources/android/native_app_glue )
    target_link_libraries( evergreen_core PUBLIC android log EGL GLESv3 GLESv2 OpenSLES m )
endif()
target_link_libraries( evergreen_core PUBLIC raylib )
# The assets (the golfer's body and its motion capture) are read from beside the program, else from the source tree.
target_compile_definitions( evergreen_core PUBLIC EVERGREEN_VERSION="${PROJECT_VERSION}" EVERGREEN_ROOT="${CMAKE_SOURCE_DIR}" )
evergreen_options( evergreen_core )

# Steamworks (achievements, leaderboards, rich presence): only with the SDK from partner.steamgames.com and the game's
# App ID (docs/STEAM.md).
#   cmake --preset msvc -DEVERGREEN_STEAM=ON -DSTEAMWORKS_SDK=C:/sdk/steamworks/sdk
# Without it src/Steam.cpp does nothing and the achievements stay in the settings file only.
option( EVERGREEN_STEAM "Build with Steamworks" OFF )
set( STEAMWORKS_SDK "" CACHE PATH "The Steamworks SDK's sdk folder" )
if( EVERGREEN_STEAM )
    if( ANDROID )
        message( FATAL_ERROR "EVERGREEN_STEAM: Steam is for Windows and Linux, not Android" )
    endif()
    if( NOT EXISTS "${STEAMWORKS_SDK}/public/steam/steam_api.h" )
        message( FATAL_ERROR "EVERGREEN_STEAM: STEAMWORKS_SDK does not point at the SDK's sdk folder" )
    endif()
    if( WIN32 )
        set( STEAM_LIB "${STEAMWORKS_SDK}/redistributable_bin/win64/steam_api64.lib" )
        set( STEAM_DLL "${STEAMWORKS_SDK}/redistributable_bin/win64/steam_api64.dll" )
    else()
        set( STEAM_LIB "${STEAMWORKS_SDK}/redistributable_bin/linux64/libsteam_api.so" )
        set( STEAM_DLL "${STEAM_LIB}" )
    endif()
    target_include_directories( evergreen_core PUBLIC "${STEAMWORKS_SDK}/public" )
    target_compile_definitions( evergreen_core PUBLIC EVERGREEN_STEAM=1 )
    target_link_libraries( evergreen_core PUBLIC "${STEAM_LIB}" )
endif()

if( ANDROID )
    # NativeActivity loads libmain.so; raylib's android_main (in its static library, kept by -u) calls main().
    add_library( Evergreen SHARED src/main.cpp )
    set_target_properties( Evergreen PROPERTIES OUTPUT_NAME main )
    target_link_options( Evergreen PRIVATE "-Wl,-u,ANativeActivity_onCreate" "-Wl,-u,android_main" "-Wl,-z,max-page-size=16384" )   # tools/build_android.ps1 strips it and keeps the symbols
else()
    add_executable( Evergreen WIN32 src/main.cpp )
endif()
target_link_libraries( Evergreen PRIVATE evergreen_core )
evergreen_options( Evergreen )
if( WIN32 )
    # The program's icon in Explorer and on the taskbar (tools/make_icon.py draws it).
    target_sources( Evergreen PRIVATE ${CMAKE_SOURCE_DIR}/res/evergreen.rc )
endif()
if( ANDROID )
    # nothing more: the C++ runtime is static (ANDROID_STL=c++_static in the preset)
elseif( MSVC )
    # A window program without a console that still starts in main().
    target_link_options( Evergreen PRIVATE /ENTRY:mainCRTStartup )
    # Line numbers for tools/crash_lines.py: the PDB stays here (the packages keep a copy beside them), the program only
    # knows its name. /OPT as without /DEBUG.
    target_compile_options( evergreen_core PRIVATE $<$<CONFIG:Release>:/Zi> )
    target_compile_options( Evergreen PRIVATE $<$<CONFIG:Release>:/Zi> )
    target_link_options( Evergreen PRIVATE $<$<CONFIG:Release>:/DEBUG /OPT:REF /OPT:ICF /PDBALTPATH:Evergreen.pdb> )
else()
    # The C++ runtime inside, so the binary runs on SteamOS and other distributions without matching libstdc++.
    target_link_options( Evergreen PRIVATE -static-libstdc++ -static-libgcc )
endif()

if( EVERGREEN_BIN_DIR )
    # A debug build goes beside it (bin/<preset>-debug): it must never lie where the packages are made from.
    set( EVERGREEN_OUT "${EVERGREEN_BIN_DIR}$<$<CONFIG:Debug>:-debug>" )
    add_custom_command( TARGET Evergreen POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E make_directory "${EVERGREEN_OUT}"
        COMMAND ${CMAKE_COMMAND} -E copy_if_different $<TARGET_FILE:Evergreen> "${EVERGREEN_OUT}" )
endif()

if( EVERGREEN_STEAM )
    # The Steam library beside the program.
    add_custom_command( TARGET Evergreen POST_BUILD
        COMMAND ${CMAKE_COMMAND} -E copy_if_different "${STEAM_DLL}" $<TARGET_FILE_DIR:Evergreen> )
endif()

if( ANDROID )
    return()   # no tests on the phone
endif()
enable_testing()
# The checks without a window (src/Sim*.cpp), one test per suite. Each runs with a scratch settings folder, so the
# player's own settings are never touched.
set( EVERGREEN_TEST_SETTINGS ${CMAKE_BINARY_DIR}/test-settings )
foreach( suite physics terrain settings rules touch career balance voices roll companions joys stickers minigolf photo save daily stats xmas cup share highlights team feasts fishing terrace friends swing crowd camera )
    add_test( NAME ${suite} COMMAND Evergreen --sim --check --suite ${suite} --settings-dir ${EVERGREEN_TEST_SETTINGS}/${suite} )
    set_tests_properties( ${suite} PROPERTIES ENVIRONMENT "EVERGREEN_SETTINGS_DIR=${EVERGREEN_TEST_SETTINGS}/${suite}" )
endforeach()
# The slow ones in parts of two courses each (simCourse(), src/Sim.h); a ninth course needs a part of its own here.
foreach( suite holes critters )
    set( parts 0,1 2,3 4,5 6,7 )
    if( suite STREQUAL critters )
        set( parts 0,1,2,3 4,5,6,7 )   # every part plans the animals of all courses
    endif()
    foreach( part ${parts} )
        string( REPLACE "," "_" name "${suite}_${part}" )
        add_test( NAME ${name} COMMAND Evergreen --sim --check --suite ${suite} --settings-dir ${EVERGREEN_TEST_SETTINGS}/${name} )
        set_tests_properties( ${name} PROPERTIES COST 100
            ENVIRONMENT "EVERGREEN_SETTINGS_DIR=${EVERGREEN_TEST_SETTINGS}/${name};EVERGREEN_SIM_COURSES=${part}" )
    endforeach()
endforeach()
# The master holes: all eight together (the gain of the bold way is only sure over all of them).
add_test( NAME master COMMAND Evergreen --sim --check --suite master --settings-dir ${EVERGREEN_TEST_SETTINGS}/master )
set_tests_properties( master PROPERTIES COST 150 PROCESSORS 8
    ENVIRONMENT "EVERGREEN_SETTINGS_DIR=${EVERGREEN_TEST_SETTINGS}/master;EVERGREEN_MASTER_THREADS=8" )
# It shares its work among threads itself.
set_tests_properties( balance PROPERTIES COST 200 PROCESSORS 8
    ENVIRONMENT "EVERGREEN_SETTINGS_DIR=${EVERGREEN_TEST_SETTINGS}/balance;EVERGREEN_BALANCE_THREADS=8" )
