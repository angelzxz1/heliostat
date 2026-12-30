cmake_minimum_required(VERSION 3.22)

# Nombre comercial (INSTRUCCIONES.md §2.7): cambiar aqui y en source/Product.h
set(RS_PRODUCT_NAME "Heliostat")
set(RS_COMPANY_NAME "Heliostat Audio")
set(RS_BUNDLE_ID "com.heliostataudio.heliostat")
set(RS_PLUGIN_CODE "Hst1")
set(RS_MANUFACTURER_CODE "Hlst")

project(RackSuite VERSION 1.0.0 LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 20)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_OSX_DEPLOYMENT_TARGET "11.0" CACHE STRING "")
if(APPLE AND NOT CMAKE_OSX_ARCHITECTURES)
    set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "" FORCE)   # universal
endif()
if(MSVC)
    set(CMAKE_MSVC_RUNTIME_LIBRARY "MultiThreaded$<$<CONFIG:Debug>:Debug>")
endif()

option(RS_WITH_NAM "Compilar el preamp Flare con NeuralAmpModelerCore" ON)
option(RS_BUILD_UNITS "Compilar tambien cada equipo como plugin suelto" ON)
option(RS_BUILD_TESTS "Compilar las pruebas" ON)
option(RS_WITH_ASIO "Standalone de Windows con controladores ASIO (cabeceras ASIO incluidas en JUCE 8; licencia Steinberg o GPLv3)" ON)

if(WIN32 AND NOT JUCE_WEBVIEW2_PACKAGE_LOCATION)
    # SDK de WebView2 (paquete NuGet Microsoft.Web.WebView2 descomprimido en external/webview2)
    set(JUCE_WEBVIEW2_PACKAGE_LOCATION "${CMAKE_CURRENT_SOURCE_DIR}/external/webview2" CACHE PATH "")
endif()
add_subdirectory(external/JUCE)
add_subdirectory(external/clap-juce-extensions EXCLUDE_FROM_ALL)   # formato CLAP (MIT)

# Icono dibujado a medida en cada tamano (JUCE solo reescala uno) y datos de version siempre al dia:
# JUCE no regenera el .rc cuando cambia el nombre del producto.
function(rs_finish_plugin target product)
    if(NOT WIN32)
        return()
    endif()
    get_target_property(dir ${target} JUCE_GENERATED_SOURCES_DIRECTORY)
    get_target_property(icon ${target} JUCE_ICON_FILE)
    if(icon)
        configure_file("${CMAKE_CURRENT_SOURCE_DIR}/packaging/assets/heliostat.ico" "${icon}" COPYONLY)
    endif()
    set(rc "${dir}/${target}_resources.rc")
    if(EXISTS "${rc}")
        file(READ "${rc}" text)
        if(NOT text MATCHES "\"ProductName\",  \"${product}\\\\0\"" OR NOT text MATCHES "${PROJECT_VERSION}")
            file(REMOVE "${rc}")
        endif()
    endif()
endfunction()

#==============================================================================
# NeuralAmpModelerCore (MIT) como biblioteca estatica
if(RS_WITH_NAM)
    set(NAM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/external/NeuralAmpModelerCore)
    file(GLOB NAM_SOURCES ${NAM_DIR}/NAM/*.cpp ${NAM_DIR}/NAM/wavenet/*.cpp ${NAM_DIR}/NAM/standard/a2/*.cpp)
    add_library(nam_core STATIC ${NAM_SOURCES})
    target_include_directories(nam_core SYSTEM PUBLIC
        ${NAM_DIR}
        ${NAM_DIR}/NAM
        ${NAM_DIR}/Dependencies
        ${NAM_DIR}/Dependencies/nlohmann
        ${NAM_DIR}/Dependencies/eigen
        ${NAM_DIR}/Dependencies/AudioDSPTools/dsp)
    target_compile_definitions(nam_core PUBLIC NAM_SAMPLE_FLOAT NAM_ENABLE_A2_FAST)
    if(WIN32)
        target_compile_definitions(nam_core PUBLIC NOMINMAX WIN32_LEAN_AND_MEAN)
    endif()
    if(MSVC)
        target_compile_options(nam_core PRIVATE /bigobj /W0 /O2)
    else()
        target_compile_options(nam_core PRIVATE -w -O3)
    endif()
    set_target_properties(nam_core PROPERTIES POSITION_INDEPENDENT_CODE ON)
endif()

#==============================================================================
# Datos binarios: especificacion de equipos (compartida con la UI) y la interfaz web compilada
juce_add_binary_data(RackSuiteSpecData HEADER_NAME BinaryData.h NAMESPACE BinaryData
    SOURCES shared/racks.json shared/rackpresets.json)

file(GLOB_RECURSE RS_UI_FILES CONFIGURE_DEPENDS ${CMAKE_CURRENT_SOURCE_DIR}/ui/dist/*)
if(NOT RS_UI_FILES)
    message(WARNING "ui/dist esta vacio: ejecutar 'npm ci && npm run build' en ui/. Se usa una pagina de reserva.")
    set(RS_UI_FILES ${CMAKE_CURRENT_SOURCE_DIR}/ui/fallback/index.html)
endif()
juce_add_binary_data(RackSuiteWebUI HEADER_NAME WebUIData.h NAMESPACE WebUIData SOURCES ${RS_UI_FILES})

#==============================================================================
# Nucleo DSP (equipos autonomos + ruteo): cada equipo es un modulo propio, reutilizable por plugins sueltos
set(RS_DSP_SOURCES
    source/core/Spec.cpp
    source/routing/Routing.cpp
    source/racks/RackFactory.cpp
    source/racks/solstice/Solstice.cpp
    source/racks/zenith/Zenith.cpp
    source/racks/horizon/Horizon.cpp
    source/racks/corona/Corona.cpp
    source/racks/twilight/Twilight.cpp
    source/racks/eclipse/Eclipse.cpp
    source/racks/flare/Flare.cpp
    source/racks/meridian/Meridian.cpp
    source/racks/aurora/Aurora.cpp
    source/racks/halo/Halo.cpp
    source/racks/lumen/Lumen.cpp
    source/racks/dusk/Dusk.cpp
    source/racks/nebula/Nebula.cpp
    source/racks/ember/Ember.cpp
    source/racks/comet/Comet.cpp
    source/racks/parallax/Parallax.cpp
    source/racks/orbit/Orbit.cpp
    source/racks/nova/Nova.cpp
    source/racks/gemini/Gemini.cpp
    source/racks/vulcan/Vulcan.cpp
    source/racks/umbra/Umbra.cpp
    source/racks/nimbus/Nimbus.cpp
    source/racks/lyra/Lyra.cpp
    source/racks/vega/Vega.cpp
    source/racks/quasar/Quasar.cpp
    source/racks/sirius/Sirius.cpp
    source/racks/pulsar/Pulsar.cpp
    source/host/ChainModel.cpp)

#==============================================================================
# Plugin anfitrion
set(RS_FORMATS VST3 Standalone)
if(APPLE)
    list(APPEND RS_FORMATS AU)
endif()

juce_add_plugin(RackSuite
    PRODUCT_NAME "${RS_PRODUCT_NAME}"
    COMPANY_NAME "${RS_COMPANY_NAME}"
    BUNDLE_ID "${RS_BUNDLE_ID}"
    PLUGIN_MANUFACTURER_CODE ${RS_MANUFACTURER_CODE}
    PLUGIN_CODE ${RS_PLUGIN_CODE}
    FORMATS ${RS_FORMATS}
    IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE
    NEEDS_MIDI_OUTPUT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS TRUE
    COPY_PLUGIN_AFTER_BUILD FALSE
    VST3_AUTO_MANIFEST FALSE   # se distribuye como un solo archivo .vst3, sin carpeta
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/packaging/assets/icon-512.png"
    NEEDS_WEBVIEW2 TRUE
    VST3_CATEGORIES Fx Dynamics EQ Reverb Delay
    AU_MAIN_TYPE kAudioUnitType_Effect
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Heliostat necesita la entrada de audio para procesar la senal.")

target_sources(RackSuite PRIVATE
    source/host/Parameters.cpp
    source/host/ChainEngine.cpp
    source/host/Presets.cpp
    source/host/PluginProcessor.cpp
    source/host/PluginEditor.cpp)

target_compile_definitions(RackSuite PUBLIC
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

if(WIN32 AND RS_WITH_ASIO)
    # Solo afecta al Standalone: dentro de una DAW el plugin usa el controlador de la DAW
    target_compile_definitions(RackSuite PUBLIC JUCE_ASIO=1)
endif()

target_link_libraries(RackSuite
    PRIVATE
        RackSuiteWebUI
        RackSuiteSpecData
        juce::juce_audio_utils
        juce::juce_audio_processors
        juce::juce_gui_extra
        juce::juce_dsp
        juce::juce_audio_formats
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Fuentes del nucleo compiladas dentro del plugin (mismas banderas JUCE que el resto del plugin)
target_sources(RackSuite PRIVATE ${RS_DSP_SOURCES})
target_include_directories(RackSuite PRIVATE source)
target_compile_definitions(RackSuite PUBLIC
    RS_PRODUCT_NAME="${RS_PRODUCT_NAME}" RS_COMPANY_NAME="${RS_COMPANY_NAME}")
if(RS_WITH_NAM)
    target_link_libraries(RackSuite PRIVATE nam_core)
    target_compile_definitions(RackSuite PRIVATE RS_WITH_NAM=1)
endif()
if(MSVC)
    target_compile_options(RackSuite PRIVATE /bigobj /utf-8)
endif()

rs_finish_plugin(RackSuite "${RS_PRODUCT_NAME}")
clap_juce_extensions_plugin(TARGET RackSuite CLAP_ID "${RS_BUNDLE_ID}" CLAP_FEATURES audio-effect multi-effects stereo)

if(RS_BUILD_UNITS)
    include(cmake/Units.cmake)
endif()

#==============================================================================
if(RS_BUILD_TESTS)
    juce_add_console_app(RackSuiteTests PRODUCT_NAME "RackSuiteTests")
    target_sources(RackSuiteTests PRIVATE tests/TestMain.cpp tests/HostTests.cpp)
    target_sources(RackSuiteTests PRIVATE ${RS_DSP_SOURCES})
    # el procesador entero (sin la interfaz web) para probar historial, presets y estado
    target_sources(RackSuiteTests PRIVATE
        source/host/Parameters.cpp source/host/ChainEngine.cpp source/host/Presets.cpp source/host/PluginProcessor.cpp)
    target_include_directories(RackSuiteTests PRIVATE source)
    target_compile_definitions(RackSuiteTests PRIVATE
        JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_UNIT_TESTS=1 RS_HEADLESS_TESTS=1
        RS_PRODUCT_NAME="${RS_PRODUCT_NAME}" RS_COMPANY_NAME="${RS_COMPANY_NAME}")
    target_link_libraries(RackSuiteTests PRIVATE
        RackSuiteSpecData
        juce::juce_audio_basics juce::juce_audio_formats juce::juce_dsp juce::juce_core juce::juce_events
        juce::juce_audio_processors juce::juce_gui_basics
        juce::juce_recommended_config_flags)
    if(RS_WITH_NAM)
        target_link_libraries(RackSuiteTests PRIVATE nam_core)
        target_compile_definitions(RackSuiteTests PRIVATE RS_WITH_NAM=1)
        target_compile_definitions(RackSuiteTests PRIVATE RS_NAM_EXAMPLES="${CMAKE_CURRENT_SOURCE_DIR}/external/NeuralAmpModelerCore/example_models")
    endif()
    if(MSVC)
        target_compile_options(RackSuiteTests PRIVATE /bigobj /utf-8)
    endif()
endif()
