# Plugins sueltos: un VST3 y un CLAP por equipo ("Heliostat Solstice", ...).
#
# Todo lo pesado (JUCE, DSP, procesador, interfaz) se compila UNA vez en RackSuiteUnitCore; cada plugin
# solo compila su envoltorio de formato y source/unit/Unit.cpp. Sin LTO: con 27 plugins en dos formatos
# el enlace tardaria horas.
#
# Los codigos de 4 letras identifican al plugin en las sesiones de las DAW: no cambiarlos nunca.

set(RS_UNITS   # clave | nombre | codigo | categorias VST3 | caracteristicas CLAP
    "solstice|Solstice|Hsol|Dynamics|compressor"
    "zenith|Zenith|Hzen|Dynamics,Mastering|limiter,mastering"
    "horizon|Horizon|Hhor|EQ|equalizer"
    "corona|Corona|Hcor|Reverb|reverb"
    "twilight|Twilight|Htwi|Delay|delay"
    "eclipse|Eclipse|Hecl|Dynamics|gate"
    "flare|Flare|Hfla|Distortion|distortion"
    "meridian|Meridian|Hmer|Tools|utility"
    "aurora|Aurora|Haur|Modulation|chorus"
    "halo|Halo|Hhal|Tools|utility"
    "lumen|Lumen|Hlum|Analyzer|utility,mastering"
    "dusk|Dusk|Hdus|Dynamics|de-esser"
    "nebula|Nebula|Hneb|Dynamics,Mastering|compressor,mastering"
    "pulsar|Pulsar|Hpul|EQ,Dynamics|equalizer"
    "ember|Ember|Hemb|Distortion|distortion"
    "comet|Comet|Hcom|Dynamics|transient-shaper"
    "parallax|Parallax|Hpar|Spatial|utility,stereo"
    "orbit|Orbit|Horb|Modulation|phaser,flanger,tremolo"
    "nova|Nova|Hnov|Distortion|distortion"
    "gemini|Gemini|Hgem|Modulation|chorus"
    "vulcan|Vulcan|Hvul|Distortion|distortion"
    "umbra|Umbra|Humb|Pitch Shift|pitch-shifter"
    "nimbus|Nimbus|Hnim|Restoration|restoration"
    "lyra|Lyra|Hlyr|Pitch Shift|pitch-correction"
    "vega|Vega|Hveg|Pitch Shift|pitch-shifter"
    "quasar|Quasar|Hqua|Filter,Modulation|filter"
    "sirius|Sirius|Hsir|Distortion|distortion")

add_library(RackSuiteUnitCore STATIC
    ${RS_DSP_SOURCES}
    source/host/Parameters.cpp
    source/host/ChainEngine.cpp
    source/host/Presets.cpp
    source/host/PluginProcessor.cpp
    source/host/PluginEditor.cpp)
target_include_directories(RackSuiteUnitCore PRIVATE source)
target_compile_definitions(RackSuiteUnitCore PRIVATE
    RS_UNIT_CORE=1
    JUCE_WEB_BROWSER=1
    JUCE_USE_WIN_WEBVIEW2_WITH_STATIC_LINKING=1
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0
    RS_PRODUCT_NAME="${RS_PRODUCT_NAME}" RS_COMPANY_NAME="${RS_COMPANY_NAME}")
target_link_libraries(RackSuiteUnitCore PRIVATE
    RackSuiteWebUI RackSuiteSpecData
    juce::juce_audio_processors juce::juce_gui_extra juce::juce_dsp juce::juce_audio_formats
    juce::juce_recommended_config_flags juce::juce_recommended_warning_flags)
if(WIN32)
    target_link_libraries(RackSuiteUnitCore PRIVATE juce::juce_webview2)
endif()
if(RS_WITH_NAM)
    target_link_libraries(RackSuiteUnitCore PRIVATE nam_core)
    target_compile_definitions(RackSuiteUnitCore PRIVATE RS_WITH_NAM=1)
endif()
if(MSVC)
    target_compile_options(RackSuiteUnitCore PRIVATE /bigobj /utf-8 /Gy /Gw)
endif()
set_target_properties(RackSuiteUnitCore PROPERTIES POSITION_INDEPENDENT_CODE TRUE
    VISIBILITY_INLINES_HIDDEN TRUE C_VISIBILITY_PRESET hidden CXX_VISIBILITY_PRESET hidden)

add_custom_target(RackSuiteUnits)   # compila todos

foreach(unit IN LISTS RS_UNITS)
    string(REPLACE "|" ";" f "${unit}")
    list(GET f 0 key)
    list(GET f 1 name)
    list(GET f 2 code)
    list(GET f 3 cats)
    list(GET f 4 feats)
    string(REPLACE "," ";" cats "${cats}")
    string(REPLACE "," ";" feats "${feats}")
    set(t RackSuiteUnit_${key})

    juce_add_plugin(${t}
        PRODUCT_NAME "${RS_PRODUCT_NAME} ${name}"
        COMPANY_NAME "${RS_COMPANY_NAME}"
        BUNDLE_ID "${RS_BUNDLE_ID}.${key}"
        PLUGIN_MANUFACTURER_CODE ${RS_MANUFACTURER_CODE}
        PLUGIN_CODE ${code}
        FORMATS VST3
        EDITOR_WANTS_KEYBOARD_FOCUS TRUE
        COPY_PLUGIN_AFTER_BUILD FALSE
        VST3_AUTO_MANIFEST FALSE
        VST3_CATEGORIES Fx ${cats})
    # juce_add_plugin enlaza los modulos de JUCE como codigo fuente: se cambian por la biblioteca comun,
    # que ya los trae compilados, y se heredan sus cabeceras y definiciones.
    set_target_properties(${t} PROPERTIES LINK_LIBRARIES RackSuiteUnitCore INTERFACE_LINK_LIBRARIES RackSuiteUnitCore)
    target_sources(${t} PRIVATE source/unit/Unit.cpp)
    target_include_directories(${t} PRIVATE $<TARGET_PROPERTY:RackSuiteUnitCore,INCLUDE_DIRECTORIES>)
    target_compile_definitions(${t} PRIVATE RS_UNIT=${key} INTERFACE $<TARGET_PROPERTY:RackSuiteUnitCore,COMPILE_DEFINITIONS>)
    target_compile_definitions(${t} PRIVATE $<TARGET_PROPERTY:RackSuiteUnitCore,COMPILE_DEFINITIONS>)
    rs_finish_plugin(${t} "${RS_PRODUCT_NAME} ${name}")
    add_dependencies(RackSuiteUnits ${t}_VST3)

    clap_juce_extensions_plugin(TARGET ${t} CLAP_ID "${RS_BUNDLE_ID}.${key}" CLAP_FEATURES audio-effect ${feats})
    add_dependencies(RackSuiteUnits ${t}_CLAP)
endforeach()
