cmake_minimum_required(VERSION 3.24)
project(MakeSkinStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

set(MAKESKIN_UVW_SOURCE_DIR "${CMAKE_CURRENT_SOURCE_DIR}/../UVW/source" CACHE PATH "Path to UVW source directory")
set(MAKESKIN_HAS_UVW FALSE)
if(EXISTS "${MAKESKIN_UVW_SOURCE_DIR}/avatar_runtime/CMakeLists.txt")
    set(UVW_AVATAR_CORE_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(UVW_AVATAR_ASSET_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    set(UVW_AVATAR_RUNTIME_BUILD_TESTS OFF CACHE BOOL "" FORCE)
    add_subdirectory("${MAKESKIN_UVW_SOURCE_DIR}/avatar_runtime" uvw_avatar_runtime_build EXCLUDE_FROM_ALL)
    set(MAKESKIN_HAS_UVW TRUE)
    message(STATUS "UVW runtime enabled from: ${MAKESKIN_UVW_SOURCE_DIR} (makeskin_rig_core active; requires C++20 on UVW-linked targets)")
else()
    message(STATUS "UVW runtime NOT found at '${MAKESKIN_UVW_SOURCE_DIR}': makeskin_rig_core and UvwRigBackendTests disabled.")
endif()

add_library(makeskin_uv_core STATIC
    src/uv/TwoPartSkinRemapper.cpp
    src/uv/TwoPartSkinRemapper.hpp
    src/uv/HeadBodyUvPartitioner.cpp
    src/uv/HeadBodyUvPartitioner.hpp
    src/uv/ObjUvTriangleReader.cpp
    src/uv/ObjUvTriangleReader.hpp
    src/uv/HeadBodyAtlasConverter.cpp
    src/uv/HeadBodyAtlasConverter.hpp
    src/uv/HeadBodySeamAnalyzer.cpp
    src/uv/HeadBodySeamAnalyzer.hpp
    src/uv/HeadBodySeamClipper.cpp
    src/uv/HeadBodySeamClipper.hpp
    src/uv/HeadBodySeamBoundaryMatcher.cpp
    src/uv/HeadBodySeamBoundaryMatcher.hpp
    src/uv/HeadBodySeamVertexRegistry.cpp
    src/uv/HeadBodySeamVertexRegistry.hpp
    src/uv/HeadBodySeamAssembler.cpp
    src/uv/HeadBodySeamAssembler.hpp
    src/uv/HeadBodySeamProfile.cpp
    src/uv/HeadBodySeamProfile.hpp
    src/uv/ObjSourceIdentityReader.cpp
    src/uv/ObjSourceIdentityReader.hpp
)
target_include_directories(makeskin_uv_core PUBLIC src)
target_compile_features(makeskin_uv_core PUBLIC cxx_std_17)

if(MAKESKIN_HAS_UVW)
    add_library(makeskin_rig_core STATIC
        src/rig/IRigSession.hpp
        src/rig/UvwRigBackend.cpp
        src/rig/UvwRigBackend.hpp
    )
    target_include_directories(makeskin_rig_core PUBLIC src)
    target_link_libraries(makeskin_rig_core PUBLIC uvw::avatar_runtime)
endif()

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets LinguistTools)

qt_add_executable(MakeSkinStudio
    src/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    src/app/HeadBodySeamProfileJsonStore.cpp
    src/app/HeadBodySeamProfileJsonStore.h
    src/ui/UVEditor.cpp
    src/ui/UVEditor.h
    src/uv/UVGuideGenerator.cpp
    src/uv/UVGuideGenerator.h
    src/uv/TextureLayoutProfile.cpp
    src/uv/TextureLayoutProfile.h
    src/ui/Preview3D.cpp
    src/ui/Preview3D.h
    src/ui/FusionPanel.cpp
    src/ui/FusionPanel.h
    src/ui/FaceMorphDock.cpp
    src/ui/FaceMorphDock.h
    src/ui/SkinAssetBrowserDialog.cpp
    src/ui/SkinAssetBrowserDialog.h
    src/ui/AssetLibraryDock.cpp
    src/ui/AssetLibraryDock.h
    src/fusion/SkinFusion.cpp
    src/fusion/SkinFusion.h
    src/material/MhMatDocument.cpp
    src/material/MtlDocument.cpp
    src/material/MtlDocument.h
    src/material/MhMatDocument.h
    src/material/MhProxyDocument.cpp
    src/material/MhProxyDocument.h
    src/material/AvatarMaterialProfile.cpp
    src/material/AvatarMaterialProfile.h
    src/material/MorphTargetDocument.cpp
    src/material/MorphTargetDocument.h
    src/material/MorphTargetBlend.cpp
    src/material/MorphTargetBlend.h
)

target_link_libraries(MakeSkinStudio PRIVATE Qt6::Core Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets makeskin_uv_core)
if(MAKESKIN_HAS_UVW)
    target_link_libraries(MakeSkinStudio PRIVATE makeskin_rig_core)
endif()
target_include_directories(MakeSkinStudio PRIVATE src)

if(WIN32)
    set_target_properties(MakeSkinStudio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(TwoPartSkinRemapperTests tests/TwoPartSkinRemapperTests.cpp)
    target_link_libraries(TwoPartSkinRemapperTests PRIVATE makeskin_uv_core)
    add_test(NAME TwoPartSkinRemapperTests COMMAND TwoPartSkinRemapperTests)

    add_executable(HeadBodyUvPartitionerTests tests/HeadBodyUvPartitionerTests.cpp)
    target_link_libraries(HeadBodyUvPartitionerTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodyUvPartitionerTests COMMAND HeadBodyUvPartitionerTests)

    add_executable(ObjUvTriangleReaderTests tests/ObjUvTriangleReaderTests.cpp)
    target_link_libraries(ObjUvTriangleReaderTests PRIVATE makeskin_uv_core)
    add_test(NAME ObjUvTriangleReaderTests COMMAND ObjUvTriangleReaderTests)

    add_executable(ObjGeometricTriangleReaderTests tests/ObjGeometricTriangleReaderTests.cpp)
    target_link_libraries(ObjGeometricTriangleReaderTests PRIVATE makeskin_uv_core)
    add_test(NAME ObjGeometricTriangleReaderTests COMMAND ObjGeometricTriangleReaderTests)

    add_executable(HeadBodyAtlasConverterTests tests/HeadBodyAtlasConverterTests.cpp)
    target_link_libraries(HeadBodyAtlasConverterTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodyAtlasConverterTests COMMAND HeadBodyAtlasConverterTests)

    add_executable(HeadBodySeamAnalyzerTests tests/HeadBodySeamAnalyzerTests.cpp)
    target_link_libraries(HeadBodySeamAnalyzerTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamAnalyzerTests COMMAND HeadBodySeamAnalyzerTests)

    add_executable(HeadBodySeamClipperTests tests/HeadBodySeamClipperTests.cpp)
    target_link_libraries(HeadBodySeamClipperTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamClipperTests COMMAND HeadBodySeamClipperTests)

    add_executable(HeadBodySeamBoundaryMatcherTests tests/HeadBodySeamBoundaryMatcherTests.cpp)
    target_link_libraries(HeadBodySeamBoundaryMatcherTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamBoundaryMatcherTests COMMAND HeadBodySeamBoundaryMatcherTests)

    add_executable(HeadBodySeamVertexRegistryTests tests/HeadBodySeamVertexRegistryTests.cpp)
    target_link_libraries(HeadBodySeamVertexRegistryTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamVertexRegistryTests COMMAND HeadBodySeamVertexRegistryTests)

    add_executable(HeadBodySeamAssemblerTests tests/HeadBodySeamAssemblerTests.cpp)
    target_link_libraries(HeadBodySeamAssemblerTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamAssemblerTests COMMAND HeadBodySeamAssemblerTests)
    add_executable(HeadBodySeamProfileTests tests/HeadBodySeamProfileTests.cpp)
    target_link_libraries(HeadBodySeamProfileTests PRIVATE makeskin_uv_core)
    add_test(NAME HeadBodySeamProfileTests COMMAND HeadBodySeamProfileTests)

    add_executable(ObjSourceIdentityReaderTests tests/ObjSourceIdentityReaderTests.cpp)
    target_link_libraries(ObjSourceIdentityReaderTests PRIVATE makeskin_uv_core)
    add_test(NAME ObjSourceIdentityReaderTests COMMAND ObjSourceIdentityReaderTests)

    add_executable(HeadBodySeamProfileJsonStoreTests
        tests/HeadBodySeamProfileJsonStoreTests.cpp
        src/app/HeadBodySeamProfileJsonStore.cpp
        src/app/HeadBodySeamProfileJsonStore.h
    )
    target_include_directories(HeadBodySeamProfileJsonStoreTests PRIVATE src)
    target_link_libraries(HeadBodySeamProfileJsonStoreTests PRIVATE Qt6::Core makeskin_uv_core)
    add_test(NAME HeadBodySeamProfileJsonStoreTests COMMAND HeadBodySeamProfileJsonStoreTests)

    add_executable(Hm08SeamCandidateScanTests tests/Hm08SeamCandidateScanTests.cpp)
    target_link_libraries(Hm08SeamCandidateScanTests PRIVATE makeskin_uv_core)
    add_test(NAME Hm08SeamCandidateScanTests COMMAND Hm08SeamCandidateScanTests)
    set_tests_properties(Hm08SeamCandidateScanTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

    if(MAKESKIN_HAS_UVW)
        add_executable(UvwRigBackendTests tests/UvwRigBackendTests.cpp)
        target_link_libraries(UvwRigBackendTests PRIVATE makeskin_rig_core)
        add_test(NAME UvwRigBackendTests COMMAND UvwRigBackendTests)
    endif()

    add_executable(MhMatDocumentTests
        tests/MhMatDocumentTests.cpp
        src/material/MhMatDocument.cpp
        src/material/MhMatDocument.h
    )
    target_include_directories(MhMatDocumentTests PRIVATE src)
    add_test(NAME MhMatDocumentTests COMMAND MhMatDocumentTests)

    add_executable(MtlDocumentTests
        tests/MtlDocumentTests.cpp
        src/material/MtlDocument.cpp
        src/material/MtlDocument.h
    )
    target_include_directories(MtlDocumentTests PRIVATE src)
    add_test(NAME MtlDocumentTests COMMAND MtlDocumentTests)

    add_executable(AvatarMaterialProfileTests
        tests/AvatarMaterialProfileTests.cpp
        src/material/AvatarMaterialProfile.cpp
        src/material/AvatarMaterialProfile.h
        src/material/MhMatDocument.cpp
        src/material/MhMatDocument.h
    )
    target_include_directories(AvatarMaterialProfileTests PRIVATE src)
    add_test(NAME AvatarMaterialProfileTests COMMAND AvatarMaterialProfileTests)

    add_executable(MhProxyDocumentTests
        tests/MhProxyDocumentTests.cpp
        src/material/MhProxyDocument.cpp
        src/material/MhProxyDocument.h
    )
    target_include_directories(MhProxyDocumentTests PRIVATE src)
    add_test(NAME MhProxyDocumentTests COMMAND MhProxyDocumentTests)

    add_executable(MorphTargetDocumentTests
        tests/MorphTargetDocumentTests.cpp
        src/material/MorphTargetDocument.cpp
        src/material/MorphTargetDocument.h
    )
    target_include_directories(MorphTargetDocumentTests PRIVATE src)
    target_link_libraries(MorphTargetDocumentTests PRIVATE Qt6::Widgets)
    add_test(NAME MorphTargetDocumentTests COMMAND MorphTargetDocumentTests)
    set_tests_properties(MorphTargetDocumentTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

    add_executable(MorphTargetBlendTests
        tests/MorphTargetBlendTests.cpp
        src/material/MorphTargetBlend.cpp
        src/material/MorphTargetBlend.h
    )
    target_include_directories(MorphTargetBlendTests PRIVATE src)
    target_link_libraries(MorphTargetBlendTests PRIVATE Qt6::Widgets)
    add_test(NAME MorphTargetBlendTests COMMAND MorphTargetBlendTests)

    add_executable(UVGuideLayerTests
        tests/UVGuideLayerTests.cpp
        src/ui/UVEditor.cpp
        src/ui/UVEditor.h
    )
    target_include_directories(UVGuideLayerTests PRIVATE src)
    target_link_libraries(UVGuideLayerTests PRIVATE Qt6::Widgets)
    add_test(NAME UVGuideLayerTests COMMAND UVGuideLayerTests)
    set_tests_properties(UVGuideLayerTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(TextureLayoutProfileTests
        tests/TextureLayoutProfileTests.cpp
        src/uv/TextureLayoutProfile.cpp
        src/uv/TextureLayoutProfile.h
    )
    target_include_directories(TextureLayoutProfileTests PRIVATE src)
    target_link_libraries(TextureLayoutProfileTests PRIVATE Qt6::Core)
    add_test(NAME TextureLayoutProfileTests COMMAND TextureLayoutProfileTests)

    add_executable(UVGuideGeneratorTests
        tests/UVGuideGeneratorTests.cpp
        src/uv/UVGuideGenerator.cpp
        src/uv/UVGuideGenerator.h
    )
    target_include_directories(UVGuideGeneratorTests PRIVATE src)
    target_link_libraries(UVGuideGeneratorTests PRIVATE Qt6::Widgets)
    add_test(NAME UVGuideGeneratorTests COMMAND UVGuideGeneratorTests)

    add_executable(Preview3DMaterialSlotTests
        tests/Preview3DMaterialSlotTests.cpp
        src/ui/Preview3D.cpp
        src/ui/Preview3D.h
        src/material/MorphTargetDocument.cpp
        src/material/MorphTargetDocument.h
        src/material/MorphTargetBlend.cpp
        src/material/MorphTargetBlend.h
        src/material/MtlDocument.cpp
        src/material/MtlDocument.h
        src/material/MhProxyDocument.cpp
        src/material/MhProxyDocument.h
    )
    target_include_directories(Preview3DMaterialSlotTests PRIVATE src)
    target_link_libraries(Preview3DMaterialSlotTests PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets)
    add_test(NAME Preview3DMaterialSlotTests COMMAND Preview3DMaterialSlotTests)
    set_tests_properties(Preview3DMaterialSlotTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")
endif()

install(TARGETS MakeSkinStudio RUNTIME DESTINATION bin)
# The official MakeHuman CC0 asset bundle is staged locally by
# tools/Download-MakeHumanAssets.ps1 and copied beside the executable.
add_custom_command(TARGET MakeSkinStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/makehuman"
            "$<TARGET_FILE_DIR:MakeSkinStudio>/assets/makehuman"
)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/makehuman/"
        DESTINATION bin/assets/makehuman
        OPTIONAL)


qt_add_translations(TARGETS MakeSkinStudio
    TS_FILES
        translations/MakeSkinStudio_zh_CN.ts
        translations/MakeSkinStudio_ja_JP.ts
        translations/MakeSkinStudio_ko_KR.ts
        translations/MakeSkinStudio_de_DE.ts
        translations/MakeSkinStudio_fr_FR.ts
    RESOURCE_PREFIX "/i18n"
)
