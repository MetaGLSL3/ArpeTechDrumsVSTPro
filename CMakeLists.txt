cmake_minimum_required(VERSION 3.22)
project(ArpeTechDrumsVSTPro VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")

if(NOT WIN32)
    message(FATAL_ERROR "ArpeTechDrumsVST Pro builds on Windows only")
endif()

add_compile_options(/utf-8)

option(ATD_SANITIZE_ADDRESS "Build with AddressSanitizer" OFF)
if(ATD_SANITIZE_ADDRESS)
    add_compile_options(/fsanitize=address /Zi)
    add_link_options(/INCREMENTAL:NO /DEBUG)
    foreach(flags CMAKE_C_FLAGS_DEBUG CMAKE_CXX_FLAGS_DEBUG)
        string(REPLACE "/RTC1" "" ${flags} "${${flags}}")
    endforeach()
endif()

include(FetchContent)
FetchContent_Declare(juce GIT_REPOSITORY https://github.com/juce-framework/JUCE.git GIT_TAG 9.0.6 GIT_SHALLOW TRUE)
FetchContent_MakeAvailable(juce)

file(GLOB_RECURSE CORE_SOURCES CONFIGURE_DEPENDS Source/Core/*.cpp)
file(GLOB_RECURSE APP_SOURCES CONFIGURE_DEPENDS Source/Plugin/*.cpp Source/Ui/*.cpp Source/Visual/*.cpp Source/Standalone/*.cpp)
file(GLOB ASSET_FILES CONFIGURE_DEPENDS Assets/Png/*.png Assets/Svg/*.svg Assets/Shaders/*.vert Assets/Shaders/*.frag)
list(APPEND ASSET_FILES "${CMAKE_SOURCE_DIR}/LICENSE" "${CMAKE_SOURCE_DIR}/NOTICE")

add_library(ATDCore STATIC ${CORE_SOURCES})
target_include_directories(ATDCore PUBLIC Source)
set_target_properties(ATDCore PROPERTIES INTERPROCEDURAL_OPTIMIZATION_RELEASE ON)

add_executable(ATDSampleForge Tools/SampleForge/Main.cpp)
target_link_libraries(ATDSampleForge PRIVATE ATDCore)

set(ATD_CONTENT_DIR "${CMAKE_BINARY_DIR}/Content/Samples")
add_custom_command(OUTPUT "${ATD_CONTENT_DIR}/catalog.json"
    COMMAND ATDSampleForge "${ATD_CONTENT_DIR}"
    DEPENDS ATDSampleForge
    VERBATIM)
add_custom_target(ATDContent ALL DEPENDS "${ATD_CONTENT_DIR}/catalog.json")

juce_add_binary_data(ATDAssets NAMESPACE ATDAssets SOURCES ${ASSET_FILES})

juce_add_plugin(ArpeTechDrumsVSTPro
    PRODUCT_NAME "ArpeTechDrumsVST Pro"
    COMPANY_NAME "MetaGLSL"
    COMPANY_COPYRIGHT "Copyright (c) 2026 Patrick JAILLET - MetaGLSL"
    BUNDLE_ID com.metaglsl.ATDvstpro
    PLUGIN_MANUFACTURER_CODE Mgls
    PLUGIN_CODE ATDP
    FORMATS VST3 Standalone
    IS_SYNTH TRUE
    NEEDS_MIDI_INPUT TRUE
    NEEDS_MIDI_OUTPUT TRUE
    IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    VST3_CATEGORIES Instrument Drum
    NEEDS_CURL FALSE
    NEEDS_WEB_BROWSER FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE
    ICON_BIG "${CMAKE_SOURCE_DIR}/Assets/Icon/icon.png")

target_sources(ArpeTechDrumsVSTPro PRIVATE ${APP_SOURCES})

target_compile_definitions(ArpeTechDrumsVSTPro PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_ASIO=1
    JUCE_USE_CURL=0
    JUCE_USE_CUSTOM_PLUGIN_STANDALONE_APP=1
    JUCE_VST3_CAN_REPLACE_VST2=0)

target_link_libraries(ArpeTechDrumsVSTPro
    PRIVATE
        ATDCore
        ATDAssets
        juce::juce_audio_utils
        juce::juce_opengl
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags)

set(ATD_WARNINGS /W4 /WX)
target_compile_options(ATDCore PRIVATE ${ATD_WARNINGS})
target_compile_options(ATDSampleForge PRIVATE ${ATD_WARNINGS})
set_source_files_properties(${APP_SOURCES} PROPERTIES COMPILE_OPTIONS "${ATD_WARNINGS}")
set(ATD_STANDALONE_MAIN "${CMAKE_SOURCE_DIR}/Source/StandaloneApp/Main.cpp")
target_sources(ArpeTechDrumsVSTPro_Standalone PRIVATE "${ATD_STANDALONE_MAIN}")
set_source_files_properties("${ATD_STANDALONE_MAIN}" TARGET_DIRECTORY ArpeTechDrumsVSTPro_Standalone
    PROPERTIES COMPILE_OPTIONS "${ATD_WARNINGS}")

option(ATD_BUILD_TESTS "Build tests" ON)
if(ATD_BUILD_TESTS)
    FetchContent_Declare(Catch2 GIT_REPOSITORY https://github.com/catchorg/Catch2.git GIT_TAG v3.16.1 GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(Catch2)
    enable_testing()
    file(GLOB TEST_SOURCES CONFIGURE_DEPENDS Tests/*.cpp)
    add_executable(ATDTests ${TEST_SOURCES})
    add_dependencies(ATDTests ATDContent)
    target_link_libraries(ATDTests PRIVATE ArpeTechDrumsVSTPro ATDCore Catch2::Catch2WithMain)
    target_include_directories(ATDTests PRIVATE Source $<TARGET_PROPERTY:ArpeTechDrumsVSTPro,INCLUDE_DIRECTORIES>)
    target_compile_definitions(ATDTests PRIVATE
        $<TARGET_PROPERTY:ArpeTechDrumsVSTPro,COMPILE_DEFINITIONS>
        ATD_TEST_CONTENT_DIR="${ATD_CONTENT_DIR}"
        ATD_TEST_PRESET_DIR="${CMAKE_SOURCE_DIR}/Presets"
        ATD_TEST_INSTALLER_SCRIPT="${CMAKE_SOURCE_DIR}/Installer/ArpeTechDrumsVSTPro.iss"
        ATD_TEST_SNAPSHOT_DIR="${CMAKE_SOURCE_DIR}/build/snapshots")
    if(ATD_SANITIZE_ADDRESS)
        get_filename_component(ATD_COMPILER_DIR "${CMAKE_CXX_COMPILER}" DIRECTORY)
        set(ATD_ASAN_RUNTIME "${ATD_COMPILER_DIR}/clang_rt.asan_dynamic-x86_64.dll")
        if(NOT EXISTS "${ATD_ASAN_RUNTIME}")
            message(FATAL_ERROR "AddressSanitizer runtime not found: ${ATD_ASAN_RUNTIME}")
        endif()
        add_custom_command(TARGET ATDTests POST_BUILD
            COMMAND ${CMAKE_COMMAND} -E copy_if_different "${ATD_ASAN_RUNTIME}" "$<TARGET_FILE_DIR:ATDTests>")
    endif()
    include(${catch2_SOURCE_DIR}/extras/Catch.cmake)
    catch_discover_tests(ATDTests ADD_TAGS_AS_LABELS)
endif()
