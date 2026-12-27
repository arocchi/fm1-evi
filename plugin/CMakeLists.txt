# SPDX-License-Identifier: GPL-3.0-only
# EVI as a VST3 plugin (Windows, Linux), an app for computers, and the Android app. See plugin/README.md.
# How a firmware is compiled into a plugin (evi_core below, virtual-fm1/) comes from Virtual FM-1 by Jacob Schooley.
cmake_minimum_required(VERSION 3.22)
file(STRINGS ${CMAKE_CURRENT_SOURCE_DIR}/../VERSION evi_version LIMIT_COUNT 1)
# (Windows: the C++ runtime inside, nothing else to install)
set(CMAKE_POLICY_DEFAULT_CMP0091 NEW)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
project(EviPlugin VERSION ${evi_version} LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_POSITION_INDEPENDENT_CODE ON)
if(MSVC)
    add_compile_definitions(_CRT_SECURE_NO_WARNINGS _USE_MATH_DEFINES NOMINMAX)
endif()
get_filename_component(REPO "${CMAKE_CURRENT_SOURCE_DIR}/.." ABSOLUTE)
find_package(Python3 REQUIRED COMPONENTS Interpreter)
if(NOT CMAKE_C_COMPILER_ID MATCHES "Clang")
    message(FATAL_ERROR "EVI's core needs Clang: CC=clang CXX=clang++, or -T ClangCL with Visual Studio")
endif()

# ---- the instrument -------------------------------------------------------------------------------
# core/evi_core.c (the firmware's app, voice and effects as one unit), compiled so that each instance owns its state
set(CORE_FLAGS --prefix evp_ --flag=-ffp-contract=off --flag=-fsigned-char -DOM_HOST -DOM_WEB
    -I${REPO}/firmware/src -I${CMAKE_BINARY_DIR}/gen -I${CMAKE_CURRENT_SOURCE_DIR}/core)
if(APPLE)
    list(APPEND CORE_FLAGS "-DFEL_BSS_SECTION=\"__DATA,__felbss\"" "-DFEL_DATA_SECTION=\"__DATA,__feldata\"")
else()
    list(APPEND CORE_FLAGS "-DFEL_BSS_SECTION=\"felbss\"" "-DFEL_DATA_SECTION=\"feldata\"")
endif()
if(MSVC)      # clang-cl: the clang beside it
    get_filename_component(clangDir "${CMAKE_C_COMPILER}" DIRECTORY)
    find_program(CORE_CLANG NAMES clang clang.exe HINTS "${clangDir}" NO_DEFAULT_PATH REQUIRED)
    list(APPEND CORE_FLAGS --target x86_64-pc-windows-msvc)
else()
    set(CORE_CLANG "${CMAKE_C_COMPILER}")
    list(APPEND CORE_FLAGS --pic)
    if(CMAKE_C_COMPILER_TARGET)
        list(APPEND CORE_FLAGS --target ${CMAKE_C_COMPILER_TARGET})
    endif()
    if(CMAKE_SYSROOT)
        list(APPEND CORE_FLAGS --sysroot ${CMAKE_SYSROOT})
    endif()
endif()
# the screen's font (needs Pillow: requirements.txt)
add_custom_command(OUTPUT ${CMAKE_BINARY_DIR}/gen/felucca_font.h
    COMMAND ${CMAKE_COMMAND} -E make_directory ${CMAKE_BINARY_DIR}/gen
    COMMAND ${Python3_EXECUTABLE} tools/gen_font.py ${CMAKE_BINARY_DIR}/gen/felucca_font.h
    DEPENDS ${REPO}/tools/gen_font.py WORKING_DIRECTORY ${REPO} VERBATIM)
set(coreDir ${CMAKE_BINARY_DIR}/core/${CMAKE_CFG_INTDIR})
set(coreObj ${coreDir}/evi_core${CMAKE_C_OUTPUT_EXTENSION})
add_custom_command(OUTPUT ${coreObj}
    COMMAND ${CMAKE_COMMAND} -E make_directory ${coreDir}
    COMMAND ${Python3_EXECUTABLE} ${CMAKE_CURRENT_SOURCE_DIR}/virtual-fm1/fel_state_build.py --cc ${CORE_CLANG}
            --src ${CMAKE_CURRENT_SOURCE_DIR}/core/evi_core.c ${CORE_FLAGS}
            --out ${coreObj} --work ${coreDir}/work --depfile ${coreDir}/evi_core.d
    DEPENDS core/evi_core.c virtual-fm1/fel_state.py virtual-fm1/fel_state_build.py ${CMAKE_BINARY_DIR}/gen/felucca_font.h
    DEPFILE ${coreDir}/evi_core.d VERBATIM)
set_source_files_properties(${coreObj} PROPERTIES EXTERNAL_OBJECT TRUE GENERATED TRUE)
add_library(evi_engine STATIC src/EviEngine.cpp ${coreObj})
target_include_directories(evi_engine PUBLIC src core virtual-fm1)

enable_testing()
if(NOT ANDROID)
    add_executable(engine_test tests/engine_test.cpp)
    target_link_libraries(engine_test PRIVATE evi_engine)
    add_test(NAME engine_test COMMAND engine_test)
endif()

# ---- the plugin and the app -------------------------------------------------------------------------
set(EVI_JUCE "" CACHE PATH "A JUCE 9.0.3 checkout; empty: downloaded")
if(EVI_JUCE)
    add_subdirectory(${EVI_JUCE} ${CMAKE_BINARY_DIR}/juce)
else()
    include(FetchContent)
    FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE GIT_TAG be29c81492b6151c8ea8d14c840e1311963b3a83)
    FetchContent_MakeAvailable(juce)
endif()

juce_add_binary_data(EviFont HEADER_NAME BinaryData.h NAMESPACE BinaryData SOURCES ${REPO}/assets/fonts/BarlowSemiCondensed-SemiBold.ttf)
if(ANDROID)
    set(formats Standalone)
else()
    set(formats VST3 Standalone)
endif()
# (the two codes and the bundle id are how projects find the plugin: they never change)
juce_add_plugin(EVI
    PRODUCT_NAME "EVI"
    COMPANY_NAME "Alessio Rocchi"
    BUNDLE_ID "io.github.arocchi.evi"
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/android/app/src/main/res/mipmap/icon.png"
    PLUGIN_MANUFACTURER_CODE Aroc
    PLUGIN_CODE Evi1
    FORMATS ${formats}
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    VST3_CATEGORIES Instrument Synth
    COPY_PLUGIN_AFTER_BUILD FALSE)
target_sources(EVI PRIVATE src/EviProcessor.cpp src/EviEditor.cpp)
target_compile_definitions(EVI PUBLIC
    JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_WEBP=0 JUCE_VST3_CAN_REPLACE_VST2=0)   # (WebP: does not compile with clang-cl)
target_link_libraries(EVI PRIVATE evi_engine EviFont juce::juce_audio_utils
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(ANDROID)   # JUCE's Java side loads the app as libjuce_jni.so and finds it by its exported juce_CreateApplication
    set_target_properties(EVI_Standalone PROPERTIES OUTPUT_NAME juce_jni
        C_VISIBILITY_PRESET default CXX_VISIBILITY_PRESET default VISIBILITY_INLINES_HIDDEN OFF)
else()
    # the built VST3 loaded, played, saved and drawn, as a host does
    juce_add_console_app(host_test)
    target_sources(host_test PRIVATE tests/host_test.cpp)
    target_compile_definitions(host_test PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_USE_WEBP=0 JUCE_PLUGINHOST_VST3=1 JUCE_MODAL_LOOPS_PERMITTED=1)
    target_link_libraries(host_test PRIVATE juce::juce_audio_processors juce::juce_gui_basics juce::juce_recommended_config_flags)
    add_dependencies(host_test EVI_VST3)
    add_test(NAME host_test COMMAND host_test "${CMAKE_BINARY_DIR}/EVI_artefacts/$<CONFIG>/VST3/EVI.vst3")
endif()
