cmake_minimum_required(VERSION 3.24)
project(MakeSkinStudio VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_AUTOMOC ON)
set(CMAKE_AUTOUIC ON)
set(CMAKE_AUTORCC ON)

find_package(Qt6 6.5 REQUIRED COMPONENTS Widgets OpenGL OpenGLWidgets LinguistTools Network)
find_package(ZLIB REQUIRED)

# Local AI texture provider integration (ComfyUI) uses Qt Network.
# Its synchronous HTTP client is exercised by a dedicated configuration test.

qt_add_executable(MakeSkinStudio
    src/main.cpp
    src/app/MainWindow.cpp
    src/app/MainWindow.h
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
    src/ui/SkinAssetBrowserDialog.cpp
    src/ui/StyleConversionDialog.cpp
    src/ui/StyleConversionDialog.h
    src/ui/RegionMaskEditorDialog.cpp
    src/ui/RegionMaskEditorDialog.h
    src/ui/SkinAssetBrowserDialog.h
    src/ui/AssetLibraryDock.cpp
    src/ui/AssetLibraryDock.h
    src/ui/ShapeEditorDock.cpp
    src/ui/ShapeEditorDock.h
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
    src/material/MacroTargetStack.cpp
    src/material/MacroTargetStack.h
    src/material/AvatarStyleProfile.cpp
    src/material/AvatarStyleProfile.h
    src/material/StyleConversionProfile.cpp
    src/material/StyleConversionProfile.h
    src/material/StyleTextureInput.cpp
    src/material/StyleTextureInput.h
    src/material/StyleTextureProcessor.cpp
    src/material/StyleTextureProcessor.h
    src/material/StyleTextureBatchProcessor.cpp
    src/material/StyleTextureBatchProcessor.h
    src/material/StyleTextureBatchManifest.cpp
    src/material/StyleTextureBatchManifest.h
    src/material/DeterministicColorGradeBackend.cpp
    src/material/DeterministicColorGradeBackend.h
    src/material/IStyleTextureBackend.h
    src/material/StylePromptPolicy.cpp
    src/material/StylePromptPolicy.h
    src/material/IImageToImageProvider.h
    src/material/AIStyleTextureBackend.cpp
    src/material/AIStyleTextureBackend.h
    src/material/ComfyUIImageToImageProvider.cpp
    src/material/ComfyUIImageToImageProvider.h
)

target_link_libraries(MakeSkinStudio PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets Qt6::Network ZLIB::ZLIB)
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
    target_link_libraries(MorphTargetDocumentTests PRIVATE Qt6::Widgets ZLIB::ZLIB)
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

    add_executable(MacroTargetStackTests
        tests/MacroTargetStackTests.cpp
        src/material/MacroTargetStack.cpp
        src/material/MacroTargetStack.h
    )
    target_include_directories(MacroTargetStackTests PRIVATE src)
    target_link_libraries(MacroTargetStackTests PRIVATE Qt6::Core)
    add_test(NAME MacroTargetStackTests COMMAND MacroTargetStackTests)

    add_executable(AvatarStyleProfileTests
        tests/AvatarStyleProfileTests.cpp
        src/material/AvatarStyleProfile.cpp
        src/material/AvatarStyleProfile.h
    )
    target_include_directories(AvatarStyleProfileTests PRIVATE src)
    target_link_libraries(AvatarStyleProfileTests PRIVATE Qt6::Core)
    add_test(NAME AvatarStyleProfileTests COMMAND AvatarStyleProfileTests)
    set_tests_properties(AvatarStyleProfileTests PROPERTIES WORKING_DIRECTORY "${CMAKE_SOURCE_DIR}")

    add_executable(StyleConversionProfileTests
        tests/StyleConversionProfileTests.cpp
        src/material/StyleConversionProfile.cpp
        src/material/StyleConversionProfile.h
    )
    target_include_directories(StyleConversionProfileTests PRIVATE src)
    target_link_libraries(StyleConversionProfileTests PRIVATE Qt6::Core)
    add_test(NAME StyleConversionProfileTests COMMAND StyleConversionProfileTests)

    add_executable(StylePromptPolicyTests
        tests/StylePromptPolicyTests.cpp
        src/material/StylePromptPolicy.cpp
        src/material/StylePromptPolicy.h
        src/material/StyleConversionProfile.cpp
        src/material/StyleConversionProfile.h
    )
    target_include_directories(StylePromptPolicyTests PRIVATE src)
    target_link_libraries(StylePromptPolicyTests PRIVATE Qt6::Core)
    add_test(NAME StylePromptPolicyTests COMMAND StylePromptPolicyTests)

    add_executable(AIStyleTextureBackendTests
        tests/AIStyleTextureBackendTests.cpp
        src/material/AIStyleTextureBackend.cpp
        src/material/AIStyleTextureBackend.h
        src/material/IImageToImageProvider.h
        src/material/StylePromptPolicy.cpp
        src/material/StylePromptPolicy.h
        src/material/StyleConversionProfile.cpp
        src/material/StyleConversionProfile.h
        src/material/IStyleTextureBackend.h
    )
    target_include_directories(AIStyleTextureBackendTests PRIVATE src)
    target_link_libraries(AIStyleTextureBackendTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME AIStyleTextureBackendTests COMMAND AIStyleTextureBackendTests)

    add_executable(ComfyUIImageToImageProviderTests
        tests/ComfyUIImageToImageProviderTests.cpp
        src/material/ComfyUIImageToImageProvider.cpp
        src/material/ComfyUIImageToImageProvider.h
        src/material/IImageToImageProvider.h
    )
    target_include_directories(ComfyUIImageToImageProviderTests PRIVATE src)
    target_link_libraries(ComfyUIImageToImageProviderTests PRIVATE Qt6::Core Qt6::Gui Qt6::Network)
    add_test(NAME ComfyUIImageToImageProviderTests COMMAND ComfyUIImageToImageProviderTests)

    add_executable(RegionMaskEditorTests
        tests/RegionMaskEditorTests.cpp
        src/ui/RegionMaskEditorDialog.cpp
        src/ui/RegionMaskEditorDialog.h
    )
    target_include_directories(RegionMaskEditorTests PRIVATE src)
    target_link_libraries(RegionMaskEditorTests PRIVATE Qt6::Widgets)
    add_test(NAME RegionMaskEditorTests COMMAND RegionMaskEditorTests)
    set_tests_properties(RegionMaskEditorTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

    add_executable(StyleTextureInputTests
        tests/StyleTextureInputTests.cpp
        src/material/StyleTextureInput.cpp
        src/material/StyleTextureInput.h
    )
    target_include_directories(StyleTextureInputTests PRIVATE src)
    target_link_libraries(StyleTextureInputTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME StyleTextureInputTests COMMAND StyleTextureInputTests)

    add_executable(StyleTextureProcessorTests
        tests/StyleTextureProcessorTests.cpp
        src/material/StyleConversionProfile.cpp
        src/material/StyleConversionProfile.h
        src/material/StyleTextureInput.cpp
        src/material/StyleTextureInput.h
        src/material/StyleTextureProcessor.cpp
        src/material/StyleTextureProcessor.h
        src/material/DeterministicColorGradeBackend.cpp
        src/material/DeterministicColorGradeBackend.h
        src/material/IStyleTextureBackend.h
        src/material/IImageToImageProvider.h
        src/material/AIStyleTextureBackend.cpp
        src/material/AIStyleTextureBackend.h
        src/material/StylePromptPolicy.cpp
        src/material/StylePromptPolicy.h
    )
    target_include_directories(StyleTextureProcessorTests PRIVATE src)
    target_link_libraries(StyleTextureProcessorTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME StyleTextureProcessorTests COMMAND StyleTextureProcessorTests)

    add_executable(StyleTextureBatchProcessorTests
        tests/StyleTextureBatchProcessorTests.cpp
        src/material/StyleConversionProfile.cpp
        src/material/StyleConversionProfile.h
        src/material/StyleTextureInput.cpp
        src/material/StyleTextureInput.h
        src/material/StyleTextureProcessor.cpp
        src/material/StyleTextureProcessor.h
        src/material/StyleTextureBatchProcessor.cpp
        src/material/StyleTextureBatchProcessor.h
        src/material/DeterministicColorGradeBackend.cpp
        src/material/DeterministicColorGradeBackend.h
        src/material/IStyleTextureBackend.h
    )
    target_include_directories(StyleTextureBatchProcessorTests PRIVATE src)
    target_link_libraries(StyleTextureBatchProcessorTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME StyleTextureBatchProcessorTests COMMAND StyleTextureBatchProcessorTests)

    add_executable(StyleTextureBatchManifestTests
        tests/StyleTextureBatchManifestTests.cpp
        src/material/StyleTextureBatchManifest.cpp
        src/material/StyleTextureBatchManifest.h
        src/material/StyleTextureInput.cpp
        src/material/StyleTextureInput.h
    )
    target_include_directories(StyleTextureBatchManifestTests PRIVATE src)
    target_link_libraries(StyleTextureBatchManifestTests PRIVATE Qt6::Core Qt6::Gui)
    add_test(NAME StyleTextureBatchManifestTests COMMAND StyleTextureBatchManifestTests)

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

    add_executable(RegionMaskEditorTests
        tests/RegionMaskEditorTests.cpp
        src/ui/RegionMaskEditorDialog.cpp
        src/ui/RegionMaskEditorDialog.h
    )
    target_include_directories(RegionMaskEditorTests PRIVATE src)
    target_link_libraries(RegionMaskEditorTests PRIVATE Qt6::Widgets)
    add_test(NAME RegionMaskEditorTests COMMAND RegionMaskEditorTests)
    set_tests_properties(RegionMaskEditorTests PROPERTIES ENVIRONMENT "QT_QPA_PLATFORM=offscreen")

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
    )
    target_include_directories(Preview3DMaterialSlotTests PRIVATE src)
    target_link_libraries(Preview3DMaterialSlotTests PRIVATE Qt6::Widgets Qt6::OpenGL Qt6::OpenGLWidgets ZLIB::ZLIB)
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

add_custom_command(TARGET MakeSkinStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/avatar-styles"
            "$<TARGET_FILE_DIR:MakeSkinStudio>/assets/avatar-styles"
)

add_custom_command(TARGET MakeSkinStudio POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
            "${CMAKE_SOURCE_DIR}/assets/style-conversion"
            "$<TARGET_FILE_DIR:MakeSkinStudio>/assets/style-conversion"
)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/makehuman/"
        DESTINATION bin/assets/makehuman
        OPTIONAL)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/avatar-styles/"
        DESTINATION bin/assets/avatar-styles
        OPTIONAL)

install(DIRECTORY "${CMAKE_SOURCE_DIR}/assets/style-conversion/"
        DESTINATION bin/assets/style-conversion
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
