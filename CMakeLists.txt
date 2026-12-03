cmake_minimum_required(VERSION 3.24)
project(MakeSkinStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets LinguistTools)

qt_add_executable(MakeSkinStudio
    src/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.h
    src/ui/UVEditor.cpp
    src/ui/UVEditor.h
    src/uv/UVGuideGenerator.cpp
    src/uv/UVGuideGenerator.h
    src/uv/TextureLayoutProfile.cpp
    src/uv/UVFeatureMappingProfile.cpp
    src/uv/UVFeatureMappingProfile.h
    src/uv/TextureLayoutProfile.h
    src/ui/Preview3D.cpp
    src/ui/Preview3D.h
    src/ui/FusionPanel.cpp
    src/ui/FusionPanel.h
    src/ui/SkinAssetBrowserDialog.cpp
    src/ui/SkinAssetBrowserDialog.h
    src/ui/AssetLibraryDock.cpp
    src/ui/AssetLibraryDock.h
    src/ui/FaceMorphDock.cpp
    src/ui/FaceMorphDock.h
    src/fusion/SkinFusion.cpp
    src/fusion/SkinFusion.h
    src/material/MhMatDocument.cpp
    src/material/MhMatDocument.h
    src/material/MhProxyDocument.cpp
    src/material/MhProxyDocument.h
    src/material/MorphTargetDocument.cpp
    src/material/MorphTargetDocument.h
    src/material/MorphTargetBlend.cpp
    src/material/MorphTargetBlend.h
    src/autofit/FaceLandmarkMeasurements.cpp
    src/autofit/FaceLandmarkMeasurements.h
    src/autofit/PhotoMeasurement.cpp
    src/autofit/PhotoMeasurement.h
    src/autofit/MorphCalibrationProfile.cpp
    src/autofit/MorphCalibrationProfile.h
    src/autofit/MeshMorphCalibrationSampler.cpp
    src/autofit/MeshMorphCalibrationSampler.h
    src/autofit/MorphParameterSolver.cpp
    src/autofit/MorphParameterSolver.h
    src/autofit/PhotoLandmarkWidget.cpp
    src/autofit/PhotoLandmarkWidget.h
    src/autofit/AvatarAutoFitDialog.cpp
    src/autofit/AvatarAutoFitDialog.h
    src/headtexture/FacePatchComposer.cpp
    src/headtexture/FacePatchComposer.h
)

target_link_libraries(MakeSkinStudio PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets)
target_include_directories(MakeSkinStudio PRIVATE src)

if(WIN32)
    set_target_properties(MakeSkinStudio PROPERTIES WIN32_EXECUTABLE TRUE)
endif()

include(CTest)
if(BUILD_TESTING)
    add_executable(MhMatDocumentTests
        tests/MhMatDocumentTests.cpp
        src/material/MhMatDocument.cpp
        src/material/MhMatDocument.h
    )
    target_include_directories(MhMatDocumentTests PRIVATE src)
    add_test(NAME MhMatDocumentTests COMMAND MhMatDocumentTests)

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

    add_executable(UVFeatureMappingProfileTests
        tests/UVFeatureMappingProfileTests.cpp
        src/uv/UVFeatureMappingProfile.cpp
        src/uv/UVFeatureMappingProfile.h
        src/headtexture/FacePatchComposer.cpp
        src/headtexture/FacePatchComposer.h
    )
    target_include_directories(UVFeatureMappingProfileTests PRIVATE src)
    target_link_libraries(UVFeatureMappingProfileTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME UVFeatureMappingProfileTests COMMAND UVFeatureMappingProfileTests)

    add_executable(TextureLayoutProfileTests
        tests/TextureLayoutProfileTests.cpp
        src/uv/TextureLayoutProfile.cpp
        src/uv/TextureLayoutProfile.h
    )
    target_include_directories(TextureLayoutProfileTests PRIVATE src)
    target_link_libraries(TextureLayoutProfileTests PRIVATE Qt6::Core)
    add_test(NAME TextureLayoutProfileTests COMMAND TextureLayoutProfileTests)

    add_executable(OfflineAutoFitCoreTests
        tests/OfflineAutoFitCoreTests.cpp
        src/autofit/FaceLandmarkMeasurements.cpp
        src/autofit/FaceLandmarkMeasurements.h
        src/autofit/PhotoMeasurement.cpp
        src/autofit/PhotoMeasurement.h
        src/autofit/MorphCalibrationProfile.cpp
        src/autofit/MorphCalibrationProfile.h
        src/autofit/MeshMorphCalibrationSampler.cpp
        src/autofit/MeshMorphCalibrationSampler.h
        src/material/MorphTargetDocument.cpp
        src/material/MorphTargetDocument.h
        src/material/MorphTargetBlend.cpp
        src/material/MorphTargetBlend.h
        src/autofit/MorphParameterSolver.cpp
        src/autofit/MorphParameterSolver.h
    )
    target_include_directories(OfflineAutoFitCoreTests PRIVATE src)
    target_link_libraries(OfflineAutoFitCoreTests PRIVATE Qt6::Core Qt6::Widgets)
    add_test(NAME OfflineAutoFitCoreTests COMMAND OfflineAutoFitCoreTests)

    add_executable(FacePatchComposerTests
        tests/FacePatchComposerTests.cpp
        src/headtexture/FacePatchComposer.cpp
        src/headtexture/FacePatchComposer.h
    )
    target_include_directories(FacePatchComposerTests PRIVATE src)
    target_link_libraries(FacePatchComposerTests PRIVATE Qt6::Gui)
    add_test(NAME FacePatchComposerTests COMMAND FacePatchComposerTests)

    add_executable(UVGuideGeneratorTests
        tests/UVGuideGeneratorTests.cpp
        src/uv/UVGuideGenerator.cpp
        src/uv/UVGuideGenerator.h
    )
    target_include_directories(UVGuideGeneratorTests PRIVATE src)
    target_link_libraries(UVGuideGeneratorTests PRIVATE Qt6::Widgets)
    add_test(NAME UVGuideGeneratorTests COMMAND UVGuideGeneratorTests)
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
