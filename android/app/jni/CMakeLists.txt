# Native part of LMPlayer for Android: SDL2 (libSDL2.so) and the player itself (libmain.so),
# built from the same C sources as the Linux version in ../../../source.
cmake_minimum_required(VERSION 3.18)
project(LMPlayerAndroid C CXX)

# SDL 2.32.10 -- the Java files in app/src/main/java/org/libsdl/app come from this exact version,
# so keep the two in step. Put an SDL source folder at app/jni/SDL to build without downloading it.
set(SDL_SHARED ON CACHE BOOL "" FORCE)
set(SDL_STATIC OFF CACHE BOOL "" FORCE)
set(SDL_TEST OFF CACHE BOOL "" FORCE)
if(EXISTS ${CMAKE_CURRENT_SOURCE_DIR}/SDL/CMakeLists.txt)
    add_subdirectory(SDL)
else()
    include(FetchContent)
    FetchContent_Declare(SDL2 URL https://github.com/libsdl-org/SDL/releases/download/release-2.32.10/SDL2-2.32.10.tar.gz)
    FetchContent_MakeAvailable(SDL2)
endif()

set(LM ${CMAKE_CURRENT_SOURCE_DIR}/../../../source)
add_library(main SHARED
    ${LM}/src/main.c
    ${LM}/src/media.c
    ${LM}/src/skin.c
    ${LM}/src/audio.c
    ${LM}/src/impl.c
    ${LM}/src/android.c) # android.c takes the place of mkeys.c (Linux desktop media keys)
set_target_properties(main PROPERTIES C_STANDARD 11 C_EXTENSIONS ON)
target_include_directories(main PRIVATE ${LM}/src ${LM}/vendor/miniaudio ${LM}/vendor/stb)
target_compile_options(main PRIVATE -O2 -w)
# the built-in skins are not linked in on Android: they are an APK asset (app/build.gradle copies source/skins.pack)
target_link_libraries(main PRIVATE SDL2::SDL2 android log m dl)
