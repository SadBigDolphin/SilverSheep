juce_add_plugin(SilverSheep
    VERSION 0.1.2
    COMPANY_NAME "Melancholy Dolphin"
    BUNDLE_ID com.melancholydolphin.silversheep
    PLUGIN_MANUFACTURER_CODE Mdph
    PLUGIN_CODE SsFz
    PRODUCT_NAME "Silver Sheep"
    FORMATS VST3 Standalone
    VST3_CATEGORIES Fx Distortion
    COPY_PLUGIN_AFTER_BUILD FALSE)

juce_add_binary_data(SilverSheepArt NAMESPACE SheepArt HEADER_NAME SheepArt.h
    SOURCES Assets/Sheep.png Assets/Poses.png)
target_sources(SilverSheep PRIVATE Source/Processor.cpp Source/Processor.h
    Source/Engine.h Source/Parameters.h Source/Panel.h Source/Panel.cpp Source/Editor.cpp)
target_compile_features(SilverSheep PRIVATE cxx_std_20)
target_compile_definitions(SilverSheep PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(SilverSheep PRIVATE SilverSheepArt juce::juce_audio_utils juce::juce_dsp
    PUBLIC juce::juce_recommended_config_flags)

option(SILVER_SHEEP_TESTS "Build Silver Sheep VST3 and editor checks" OFF)
if(SILVER_SHEEP_TESTS)
    add_executable(SilverSheepChecks Tests/Checks.cpp)
    target_compile_features(SilverSheepChecks PRIVATE cxx_std_20)
    target_link_libraries(SilverSheepChecks PRIVATE SilverSheep)
    target_include_directories(SilverSheepChecks PRIVATE $<TARGET_PROPERTY:SilverSheep,INCLUDE_DIRECTORIES>)
    target_compile_definitions(SilverSheepChecks PRIVATE $<TARGET_PROPERTY:SilverSheep,COMPILE_DEFINITIONS>)

    juce_add_console_app(SilverSheepHost VERSION 0.1.0 PRODUCT_NAME "SilverSheepHost")
    target_sources(SilverSheepHost PRIVATE Tests/Host.cpp)
    target_compile_features(SilverSheepHost PRIVATE cxx_std_20)
    target_compile_definitions(SilverSheepHost PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
    target_link_libraries(SilverSheepHost PRIVATE juce::juce_audio_processors juce::juce_audio_formats
        juce::juce_recommended_config_flags)
endif()

if(MSVC)
    foreach(t SilverSheep SilverSheepChecks SilverSheepHost)
        if(TARGET ${t})
            target_compile_options(${t} PRIVATE /MP5 /utf-8)
        endif()
    endforeach()
endif()
