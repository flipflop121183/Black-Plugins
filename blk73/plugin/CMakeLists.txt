# ── BLK-73 plugin (JUCE) ─────────────────────────────────────────────────────
juce_add_plugin(BLK73
    COMPANY_NAME            "Black Plugins"
    COMPANY_WEBSITE         "https://github.com/flipflop121183/Black-Plugins"
    BUNDLE_ID               com.blackplugins.blk73
    PLUGIN_MANUFACTURER_CODE Blkp
    PLUGIN_CODE             Bk73
    PRODUCT_NAME            "BLK-73"
    DESCRIPTION             "Class-A preamp and inductor EQ channel strip"
    FORMATS                 VST3 Standalone
    IS_SYNTH                FALSE
    NEEDS_MIDI_INPUT        FALSE
    NEEDS_MIDI_OUTPUT       FALSE
    IS_MIDI_EFFECT          FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE
    VST3_CATEGORIES         Fx EQ Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

target_sources(BLK73 PRIVATE
    PluginProcessor.cpp
    PluginEditor.cpp
    ui/Controls.cpp)

# Rendered hardware assets (blk73/assets/render/render_assets.py), embedded in the binary.
juce_add_binary_data(BLK73Assets
    HEADER_NAME BLK73Assets.h
    NAMESPACE BLK73Assets
    SOURCES
        ../assets/gain_red.png
        ../assets/ring_5.png
        ../assets/ring_7.png
        ../assets/cap.png
        ../assets/trim.png
        ../assets/lamp.png
        ../assets/plate.png)

target_compile_definitions(BLK73 PUBLIC
    JUCE_WEB_BROWSER=0
    JUCE_USE_CURL=0
    JUCE_VST3_CAN_REPLACE_VST2=0
    JUCE_DISPLAY_SPLASH_SCREEN=0)

target_link_libraries(BLK73
    PRIVATE
        blk73_dsp
        BLK73Assets
        juce::juce_audio_utils
        juce::juce_dsp
    PUBLIC
        juce::juce_recommended_config_flags
        juce::juce_recommended_lto_flags
        juce::juce_recommended_warning_flags)

# Headless processor tests (block-size invariance, quality switching, state round trip).
add_executable(blk73_plugin_tests tests/ProcessorTests.cpp)
# JUCE is compiled once, inside the BLK73 shared-code library; the test only borrows its
# include paths and definitions (linking the juce modules again would duplicate them).
target_link_libraries(blk73_plugin_tests PRIVATE BLK73 BLK73Assets blk73_dsp juce::juce_recommended_config_flags)
target_include_directories(blk73_plugin_tests PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}
    $<TARGET_PROPERTY:BLK73,INCLUDE_DIRECTORIES>)
target_compile_definitions(blk73_plugin_tests PRIVATE $<TARGET_PROPERTY:BLK73,COMPILE_DEFINITIONS>)
add_test(NAME blk73_plugin_tests COMMAND blk73_plugin_tests)
