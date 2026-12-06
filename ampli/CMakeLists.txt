cmake_minimum_required(VERSION 3.22)
project(Ampli VERSION 0.1.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# JUCE se descarga solo. Para usar una copia local: -DFETCHCONTENT_SOURCE_DIR_JUCE=/ruta/a/JUCE
include(FetchContent)
FetchContent_Declare(JUCE
    GIT_REPOSITORY https://github.com/juce-framework/JUCE.git
    GIT_TAG 8.0.15
    GIT_SHALLOW ON)
FetchContent_MakeAvailable(JUCE)

juce_add_plugin(Ampli
    COMPANY_NAME "Alex og"
    BUNDLE_ID "com.alexog.ampli"
    PLUGIN_MANUFACTURER_CODE Alog
    PLUGIN_CODE Ampl
    PRODUCT_NAME "Ampli"
    FORMATS Standalone VST3
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(Ampli PRIVATE
    src/Procesador.cpp
    src/Editor.cpp
    src/PanelAfinador.cpp
    src/aprender/PanelAprender.cpp
    src/aprender/Dibujo.cpp)

# Problemas y clases: los mismos JSON que usa la web (aprender/), metidos dentro del programa.
file(GLOB AMPLI_JSON_PROBLEMAS CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/../aprender/problemas/*.json)
juce_add_binary_data(AmpliDatos SOURCES ${AMPLI_JSON_PROBLEMAS} ${CMAKE_CURRENT_SOURCE_DIR}/../aprender/clases.json)
target_link_libraries(Ampli PRIVATE AmpliDatos)

target_include_directories(Ampli PRIVATE src)

# Los textos llevan tildes: que Visual Studio lea el código como UTF-8.
if (MSVC)
    target_compile_options(Ampli PRIVATE /utf-8)
endif()

target_compile_definitions(Ampli PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

# ASIO (Windows): el SDK va en third_party/asiosdk (licencia GPLv3 de Steinberg).
if (WIN32)
    target_compile_definitions(Ampli PUBLIC JUCE_ASIO=1)
    target_include_directories(Ampli PUBLIC ${CMAKE_CURRENT_SOURCE_DIR}/../third_party/asiosdk/common)
endif()

target_link_libraries(Ampli
    PRIVATE
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Prueba sin interfaz del procesado (señal de prueba → números), para comprobar el sonido sin tarjeta.
option(AMPLI_PRUEBAS "Compilar la prueba del procesado" OFF)
if (AMPLI_PRUEBAS)
    juce_add_console_app(PruebaCadena PRODUCT_NAME "PruebaCadena")
    target_sources(PruebaCadena PRIVATE pruebas/PruebaCadena.cpp)
    target_include_directories(PruebaCadena PRIVATE src)
    if (MSVC)
        target_compile_options(PruebaCadena PRIVATE /utf-8)
    endif()
    target_compile_definitions(PruebaCadena PRIVATE JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(PruebaCadena PRIVATE juce::juce_dsp juce::juce_audio_formats
        PUBLIC juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
endif()
