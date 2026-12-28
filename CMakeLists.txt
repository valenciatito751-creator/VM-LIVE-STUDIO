cmake_minimum_required(VERSION 3.22)
project(VMLiveStudio VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE: se descarga automaticamente. Para usar una copia local: -DJUCE_DIR_LOCAL=C:/JUCE
set(JUCE_DIR_LOCAL "" CACHE PATH "Carpeta de una copia local de JUCE (opcional)")
if(JUCE_DIR_LOCAL)
    add_subdirectory("${JUCE_DIR_LOCAL}" juce)
else()
    include(FetchContent)
    FetchContent_Declare(JUCE
        GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
        GIT_TAG 9.0.7
        GIT_SHALLOW TRUE)
    FetchContent_MakeAvailable(JUCE)
endif()

juce_add_gui_app(VMLiveStudio
    PRODUCT_NAME "VM LIVE STUDIO"
    COMPANY_NAME "VM"
    VERSION ${PROJECT_VERSION})

target_sources(VMLiveStudio PRIVATE
    src/Main.cpp
    src/ui/MainComponent.cpp)

target_include_directories(VMLiveStudio PRIVATE src)

target_compile_definitions(VMLiveStudio PRIVATE
    JUCE_ASIO=1          # cabeceras ASIO incluidas en JUCE (solo afecta a Windows)
    JUCE_WASAPI=1
    JUCE_DIRECTSOUND=1
    JUCE_USE_MP3AUDIOFORMAT=1
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_APPLICATION_NAME_STRING="$<TARGET_PROPERTY:VMLiveStudio,JUCE_PRODUCT_NAME>"
    JUCE_APPLICATION_VERSION_STRING="$<TARGET_PROPERTY:VMLiveStudio,JUCE_VERSION>")

if(MSVC)
    target_compile_options(VMLiveStudio PRIVATE /utf-8)
endif()

target_link_libraries(VMLiveStudio
    PRIVATE juce::juce_audio_utils
    PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)

# Pruebas del motor de audio (sin tarjeta de sonido)
include(CTest)
if(BUILD_TESTING)
    juce_add_console_app(EngineTests)
    target_sources(EngineTests PRIVATE tests/EngineTests.cpp)
    target_include_directories(EngineTests PRIVATE src)
    target_compile_definitions(EngineTests PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    if(MSVC)
        target_compile_options(EngineTests PRIVATE /utf-8)
    endif()
    target_link_libraries(EngineTests PRIVATE juce::juce_audio_devices juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags)
    add_test(NAME EngineTests COMMAND $<TARGET_FILE:EngineTests>)
endif()
