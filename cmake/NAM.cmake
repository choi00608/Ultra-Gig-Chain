# Keep the runtime private. Only the upstream core and its adapter need C++20.
function(ugc_dependency folder marker url sha)
    set(root "${CMAKE_SOURCE_DIR}/vendor")
    if(NOT EXISTS "${root}/${folder}/${marker}")
        set(archive "${root}/${folder}.tar.gz")
        file(DOWNLOAD "${url}" "${archive}" EXPECTED_HASH "SHA256=${sha}" TLS_VERIFY ON)
        file(ARCHIVE_EXTRACT INPUT "${archive}" DESTINATION "${root}")
    endif()
endfunction()

set(eigen_commit bc3b39870ecb690a623a3f49149a358b95c5781d)
ugc_dependency(NeuralAmpModelerCore-0.6.2 NAM/get_dsp.h
    "https://codeload.github.com/sdatkinson/NeuralAmpModelerCore/tar.gz/refs/tags/v0.6.2"
    c5431689c06970f4314d7457558b0de6a399a7a2ec373cd9c41a3a28517ed4af)
ugc_dependency(eigen-${eigen_commit} Eigen/Core
    "https://gitlab.com/libeigen/eigen/-/archive/${eigen_commit}/eigen-${eigen_commit}.tar.gz"
    5f6557d1aca6e959a4b955c55f2935261fd30de59c0c79e35bc6d5cbe1de22d1)
set(nam_root "${CMAKE_SOURCE_DIR}/vendor/NeuralAmpModelerCore-0.6.2")
set(eigen_root "${CMAKE_SOURCE_DIR}/vendor/eigen-${eigen_commit}")
file(GLOB_RECURSE nam_sources "${nam_root}/NAM/*.cpp")
add_library(UGCNAM STATIC ${nam_sources} Source/NamModel.cpp)
target_compile_features(UGCNAM PRIVATE cxx_std_20)
target_include_directories(UGCNAM SYSTEM PRIVATE "${nam_root}/NAM" "${nam_root}/Dependencies/nlohmann" "${eigen_root}")
target_compile_definitions(UGCNAM PRIVATE NAM_SAMPLE_FLOAT EIGEN_MPL2_ONLY NAM_ENABLE_A2_FAST)
set_target_properties(UGCNAM PROPERTIES CXX_VISIBILITY_PRESET hidden VISIBILITY_INLINES_HIDDEN YES)
# Architecture registration lives in static initialisers in separate translation units.
add_dependencies(UltraGigChain UGCNAM)
target_link_options(UltraGigChain INTERFACE "LINKER:-force_load,$<TARGET_FILE:UGCNAM>")
set_property(TARGET UltraGigChain APPEND PROPERTY INTERFACE_LINK_DEPENDS "$<TARGET_FILE:UGCNAM>")
