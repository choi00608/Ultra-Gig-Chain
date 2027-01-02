cmake_minimum_required(VERSION 3.22)
set(CMAKE_OSX_DEPLOYMENT_TARGET "12.0" CACHE STRING "Minimum macOS")
set(CMAKE_OSX_ARCHITECTURES "arm64;x86_64" CACHE STRING "Universal architectures")
project(UltraGigChain VERSION 1.0.5 LANGUAGES C CXX)
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
add_subdirectory(vendor/JUCE-9.0.5)
juce_add_binary_data(UGCDrivePresets HEADER_NAME OjdPresets.h NAMESPACE OjdPresets
    SOURCES
        "presets/OJD LP - Drive 5 Tone 5.ugcp"
        "presets/OJD HP - Drive 5 Tone 5.ugcp")
juce_add_plugin(UltraGigChain
    COMPANY_NAME "WhiteSnake Studios" BUNDLE_ID "audio.ultragigchain.fx"
    PLUGIN_MANUFACTURER_CODE Ugch PLUGIN_CODE Ugc1
    ICON_BIG "${CMAKE_CURRENT_SOURCE_DIR}/assets/UltraGigChainIcon.png"
    PRODUCT_NAME "Ultra Gig Chain"
    FORMATS AU VST3 Standalone IS_SYNTH FALSE
    NEEDS_MIDI_INPUT FALSE NEEDS_MIDI_OUTPUT FALSE IS_MIDI_EFFECT FALSE
    EDITOR_WANTS_KEYBOARD_FOCUS FALSE COPY_PLUGIN_AFTER_BUILD FALSE
    MICROPHONE_PERMISSION_ENABLED TRUE
    MICROPHONE_PERMISSION_TEXT "Ultra Gig Chain processes your guitar and audio interface input."
    VST3_CATEGORIES Fx Guitar)
if(CMAKE_SYSTEM_NAME STREQUAL "Darwin")
    set(ICON_SOURCE "${CMAKE_CURRENT_SOURCE_DIR}/assets/UltraGigChainIcon.png")
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ICON_SOURCE}")
    # Re-run the app's post-link signing step when the sealed icon resource changes.
    set_property(TARGET UltraGigChain_Standalone APPEND PROPERTY LINK_DEPENDS "${ICON_SOURCE}")
    get_target_property(ICON_OUTPUT UltraGigChain_Standalone JUCE_ICON_FILE)
    include(cmake/GenerateAppIcon.cmake)
endif()
include(cmake/NAM.cmake)
target_sources(UltraGigChain PRIVATE Source/Parameters.cpp Source/Dsp.cpp Source/Dynamics.cpp Source/DriveCharacter.cpp Source/CabinetPickup.cpp Source/IRBank.cpp Source/IRConvolver.cpp Source/TimeEffects.cpp Source/NetworkReverb.cpp Source/ReverbVoices.cpp Source/ReverbPlus.cpp Source/Transitions.cpp Source/GlobalControls.cpp Source/FactoryRigs.cpp Source/Processor.cpp Source/NamLoader.cpp Source/PresetFiles.cpp Source/Editor.cpp Source/GearUI.cpp Source/CabinetScene.cpp Source/HelpArticles.cpp Source/ModuleHelp.cpp)
target_compile_definitions(UltraGigChain PUBLIC JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0 JUCE_VST3_CAN_REPLACE_VST2=0)
target_link_libraries(UltraGigChain PUBLIC juce::juce_audio_utils juce::juce_dsp PRIVATE UGCDrivePresets juce::juce_recommended_config_flags)
set(ugc_licences
    "${CMAKE_SOURCE_DIR}/packaging/licenses/AGPL-3.0.txt"
    "${CMAKE_SOURCE_DIR}/packaging/licenses/THIRD-PARTY-LICENSES.txt")
# The repository keeps the texts in packaging/licenses. Distribution copies
# live beside their index, both in Contents/Resources and at the ZIP root.
set(ugc_notice_source "${CMAKE_SOURCE_DIR}/THIRD_PARTY_NOTICES.md")
set(ugc_notice_output "${CMAKE_CURRENT_BINARY_DIR}/notices/THIRD_PARTY_NOTICES.md")
set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${ugc_notice_source}")
file(READ "${ugc_notice_source}" ugc_notice_text)
string(REPLACE "](packaging/licenses/" "](" ugc_notice_text "${ugc_notice_text}")
file(GENERATE OUTPUT "${ugc_notice_output}" CONTENT "${ugc_notice_text}")

foreach(t UltraGigChain_AU UltraGigChain_VST3 UltraGigChain_Standalone)
    # Changes to sealed notices must also trigger the copy and signing steps.
    set_property(TARGET ${t} APPEND PROPERTY LINK_DEPENDS ${ugc_licences}
        "${CMAKE_SOURCE_DIR}/LICENSE" "${ugc_notice_source}" "${ugc_notice_output}"
        "${CMAKE_SOURCE_DIR}/vendor/JUCE-9.0.5/LICENSE.md" "${CMAKE_SOURCE_DIR}/vendor/JUCE-9.0.5/JUCE.spdx.json"
        "${eigen_root}/COPYING.MPL2" "${eigen_root}/COPYING.BSD")
    add_custom_command(TARGET ${t} POST_BUILD
        COMMAND /usr/bin/lipo "$<TARGET_FILE:${t}>" -verify_arch arm64
        COMMAND /usr/bin/lipo "$<TARGET_FILE:${t}>" -verify_arch x86_64
        COMMAND "${CMAKE_COMMAND}" -E make_directory "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different ${ugc_licences} "${CMAKE_SOURCE_DIR}/LICENSE" "${ugc_notice_output}" "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources/"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_SOURCE_DIR}/vendor/JUCE-9.0.5/LICENSE.md" "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources/JUCE-LICENSE.md"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${CMAKE_SOURCE_DIR}/vendor/JUCE-9.0.5/JUCE.spdx.json" "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources/JUCE.spdx.json"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${eigen_root}/COPYING.MPL2" "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources/Eigen-MPL2.txt"
        COMMAND "${CMAKE_COMMAND}" -E copy_if_different "${eigen_root}/COPYING.BSD" "$<TARGET_BUNDLE_DIR:${t}>/Contents/Resources/Eigen-BSD.txt"
        COMMAND /usr/bin/codesign --force --sign - --timestamp=none "$<TARGET_BUNDLE_DIR:${t}>"
        COMMAND /usr/bin/codesign --verify --deep --strict "$<TARGET_BUNDLE_DIR:${t}>" VERBATIM)
endforeach()
enable_testing()
juce_add_console_app(UGCChecks PRODUCT_NAME "UGC Checks")
target_sources(UGCChecks PRIVATE tests/Checks.cpp tests/Nam.cpp tests/FactoryRigs.cpp tests/PresetFiles.cpp tests/Dynamics.cpp tests/Gate.cpp tests/Recovery.cpp tests/Features.cpp tests/Quality.cpp tests/Character.cpp tests/ChainDI.cpp tests/Cabinet.cpp tests/CabinetScene.cpp tests/Microphones.cpp tests/Preamp.cpp tests/Advanced.cpp tests/SpaceControls.cpp tests/ReverbPlus.cpp tests/Realtime.cpp tests/Performance.cpp tests/Convolution.cpp tests/Spikes.cpp)
target_link_libraries(UGCChecks PRIVATE UltraGigChain)
add_test(NAME dsp-state-checks COMMAND UGCChecks "${CMAKE_SOURCE_DIR}")
add_test(NAME nam-checks COMMAND UGCChecks "${CMAKE_SOURCE_DIR}" --nam)
add_test(NAME convolution-checks COMMAND UGCChecks "${CMAKE_SOURCE_DIR}" --convolution)
juce_add_console_app(UGCHostChecks PRODUCT_NAME "UGC Host Checks")
target_sources(UGCHostChecks PRIVATE tests/HostChecks.cpp)
target_compile_definitions(UGCHostChecks PRIVATE JUCE_PLUGINHOST_VST3=1 JUCE_WEB_BROWSER=0 JUCE_USE_CURL=0)
target_link_libraries(UGCHostChecks PRIVATE juce::juce_audio_utils)
add_executable(UGCAUBypassChecks tests/AUBypass.cpp)
target_link_libraries(UGCAUBypassChecks PRIVATE "-framework AudioToolbox" "-framework CoreFoundation")
