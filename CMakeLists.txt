cmake_minimum_required(VERSION 3.10)
project(Aurora)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Every executable target lands in <repo root>/bin, regardless of build dir.
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY ${CMAKE_SOURCE_DIR}/bin)

# Default to Debug if no build type was specified.
if(NOT CMAKE_BUILD_TYPE)
    set(CMAKE_BUILD_TYPE Debug CACHE STRING "Build type" FORCE)
endif()

# Enable AddressSanitizer + UndefinedBehaviorSanitizer in Debug builds.
option(AURORA_ENABLE_SANITIZERS "Enable ASan/UBSan in Debug builds" ON)
if(AURORA_ENABLE_SANITIZERS AND CMAKE_BUILD_TYPE STREQUAL "Debug"
   AND (CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang"))
    add_compile_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>
                        $<$<CONFIG:Debug>:-fno-omit-frame-pointer>
                        $<$<CONFIG:Debug>:-g>)
    add_link_options($<$<CONFIG:Debug>:-fsanitize=address,undefined>)
endif()

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

set(CORE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Core)
set(CORE_INCLUDE_DIR ${CORE_DIR}/include)
set(RENDER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Render)
set(RENDER_INCLUDE_DIR ${RENDER_DIR}/include)
set(PLATFORM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Platform)
set(PLATFORM_INCLUDE_DIR ${PLATFORM_DIR}/include)
set(GLAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad)
set(GLM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glm)
set(MINIZ_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/miniz)

include_directories(
    ${CORE_INCLUDE_DIR}
    ${RENDER_INCLUDE_DIR}
    ${GLAD_DIR}
    ${GLM_DIR}
    ${MINIZ_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/extern
)

# AuroraCore - engine-wide utilities with no OpenGL/SDL dependency (byte
# buffers, file/archive I/O, logging). Everything else (Aurora, AuroraScene,
# AuroraPlatform) builds on top of this.
add_library(AuroraCore STATIC
    ${CORE_DIR}/src/Log.cpp
    ${CORE_DIR}/src/ByteArray.cpp
    ${CORE_DIR}/src/FileSystem.cpp
    ${CORE_DIR}/src/ZipArchive.cpp
    ${MINIZ_DIR}/miniz.c
)
target_include_directories(AuroraCore PUBLIC ${CORE_INCLUDE_DIR})

add_executable(ByteArraySmokeTest
    ${CORE_DIR}/tests/bytearray_smoke_test.cpp
)
target_link_libraries(ByteArraySmokeTest AuroraCore)

# Aurora render library - pure OpenGL, knows nothing about SDL/windowing.
set(RENDER_SOURCES
    ${RENDER_DIR}/src/HardwareBuffer.cpp
    ${RENDER_DIR}/src/VertexDeclaration.cpp
    ${RENDER_DIR}/src/VertexData.cpp
    ${RENDER_DIR}/src/Mesh.cpp
    ${RENDER_DIR}/src/GpuProgram.cpp
    ${RENDER_DIR}/src/Texture.cpp
    ${RENDER_DIR}/src/Sky.cpp
    ${RENDER_DIR}/src/HardwareOcclusionQuery.cpp
    ${RENDER_DIR}/src/GLStateCacheManager.cpp
    ${RENDER_DIR}/src/DepthBuffer.cpp
    ${RENDER_DIR}/src/RenderTexture.cpp
    ${RENDER_DIR}/src/GBuffer.cpp
    ${RENDER_DIR}/src/ImageBasedLighting.cpp
    ${RENDER_DIR}/src/RenderTarget.cpp
    ${RENDER_DIR}/src/Viewport.cpp
    ${RENDER_DIR}/src/FrameBufferObject.cpp
    ${RENDER_DIR}/src/TextureBuffer.cpp
    ${RENDER_DIR}/src/Material.cpp
    ${RENDER_DIR}/src/RenderSystem.cpp
    ${RENDER_DIR}/src/RenderQueue.cpp
    ${RENDER_DIR}/src/RenderPipeline.cpp
    ${RENDER_DIR}/src/PostProcess.cpp
    ${RENDER_DIR}/src/ShadowVolume.cpp
    ${RENDER_DIR}/src/Shadow/PSSMSplitCalculator.cpp
    ${RENDER_DIR}/src/Shadow/FocusedShadowCameraSetup.cpp
    ${RENDER_DIR}/src/Shadow/CascadedShadowMap.cpp
    ${RENDER_DIR}/src/Batch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad/glad.c
)

add_library(Aurora STATIC ${RENDER_SOURCES})

target_compile_definitions(Aurora PRIVATE AURORA_GL_DESKTOP)

target_link_libraries(Aurora
    AuroraCore
    ${OPENGL_LIBRARIES}
    dl
)

add_executable(MaterialSmokeTest
    ${RENDER_DIR}/tests/material_smoke_test.cpp
)
target_link_libraries(MaterialSmokeTest Aurora)

# Aurora Platform library - the only place in the project that includes SDL2.
add_library(AuroraPlatform STATIC
    ${PLATFORM_DIR}/src/Device.cpp
    ${PLATFORM_DIR}/src/Input.cpp
    ${PLATFORM_DIR}/src/SDLFileSystem.cpp
    ${PLATFORM_DIR}/src/Timer.cpp
    ${PLATFORM_DIR}/src/WindowRenderTarget.cpp
)

target_include_directories(AuroraPlatform PUBLIC
    ${PLATFORM_INCLUDE_DIR}
)

target_link_libraries(AuroraPlatform
    Aurora
    ${SDL2_LIBRARIES}
    ${OPENGL_LIBRARIES}
)
# PUBLIC: Platform/include/Aurora/Platform/Input.h itself includes
# <SDL2/SDL.h>, so anything linking AuroraPlatform (AuroraUI, AuroraScene,
# every demo) needs SDL2 on its include path too, not just AuroraPlatform's
# own .cpp files.
target_include_directories(AuroraPlatform PUBLIC ${SDL2_INCLUDE_DIRS})

# AuroraUI library - immediate-mode GUI, renders via BatchRenderer.
set(UI_DIR ${CMAKE_CURRENT_SOURCE_DIR}/GUI)
set(UI_INCLUDE_DIR ${UI_DIR}/include)

set(UI_SOURCES
    ${UI_DIR}/src/Element.cpp
    ${UI_DIR}/src/Types.cpp
    ${UI_DIR}/src/Environment.cpp
    ${UI_DIR}/src/Skin.cpp
    ${UI_DIR}/src/Font.cpp
    ${UI_DIR}/src/BitmapFont.cpp
    ${UI_DIR}/src/Widgets/Button.cpp
    ${UI_DIR}/src/Widgets/StaticText.cpp
    ${UI_DIR}/src/Widgets/CheckBox.cpp
    ${UI_DIR}/src/Widgets/RadioButton.cpp
    ${UI_DIR}/src/Widgets/GroupBox.cpp
    ${UI_DIR}/src/Widgets/Window.cpp
    ${UI_DIR}/src/Widgets/ScrollBar.cpp
    ${UI_DIR}/src/Widgets/Slider.cpp
    ${UI_DIR}/src/Widgets/ProgressBar.cpp
    ${UI_DIR}/src/Widgets/Switch.cpp
    ${UI_DIR}/src/Widgets/DragFloat.cpp
    ${UI_DIR}/src/Widgets/PropertyGrid.cpp
    ${UI_DIR}/src/Widgets/VectorField.cpp
    ${UI_DIR}/src/Widgets/ColorField.cpp
    ${UI_DIR}/src/Widgets/Toast.cpp
    ${UI_DIR}/src/Widgets/SidePanel.cpp
    ${UI_DIR}/src/Widgets/MessageBox.cpp
    ${UI_DIR}/src/Widgets/Timeline.cpp
    ${UI_DIR}/src/Widgets/Timer.cpp
    ${UI_DIR}/src/Widgets/CircularDial.cpp
    ${UI_DIR}/src/Widgets/StatusBar.cpp
    ${UI_DIR}/src/Widgets/Panel.cpp
    ${UI_DIR}/src/Widgets/BottomPanel.cpp
    ${UI_DIR}/src/Widgets/EditorWorkspace.cpp
    ${UI_DIR}/src/Layout.cpp
    ${UI_DIR}/src/Widgets/ListBox.cpp
    ${UI_DIR}/src/Widgets/TreeView.cpp
    ${UI_DIR}/src/Widgets/ComboBox.cpp
    ${UI_DIR}/src/Widgets/TabControl.cpp
    ${UI_DIR}/src/Widgets/EditBox.cpp
    ${UI_DIR}/src/Widgets/FileOpenDialog.cpp
    ${UI_DIR}/src/Widgets/FileListView.cpp
    ${UI_DIR}/src/Widgets/Image.cpp
    ${UI_DIR}/src/Widgets/Toolbar.cpp
    ${UI_DIR}/src/Widgets/ContextMenu.cpp
    ${UI_DIR}/src/Widgets/Menu.cpp
)

add_library(AuroraUI STATIC ${UI_SOURCES})
target_include_directories(AuroraUI PUBLIC ${UI_INCLUDE_DIR})
target_link_libraries(AuroraUI Aurora AuroraPlatform)

# AuroraScene - GameObject/Component graph, camera, mesh loading. Also pulls
# in AuroraPlatform's Input (FreeFlyComponent/OrbitComponent poll it directly
# every onUpdate()) - the one deliberate exception to every other module here
# staying window/SDL-free.
set(SCENE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Scene)
add_library(AuroraScene STATIC
    ${SCENE_DIR}/src/Component.cpp
    ${SCENE_DIR}/src/GameObject.cpp
    ${SCENE_DIR}/src/Components/CameraComponent.cpp
    ${SCENE_DIR}/src/Components/LightComponent.cpp
    ${SCENE_DIR}/src/Components/MeshRenderer.cpp
    ${SCENE_DIR}/src/Components/MeshBatchComponent.cpp
    ${SCENE_DIR}/src/Components/ShadowVolumeComponent.cpp
    ${SCENE_DIR}/src/Components/FreeFlyComponent.cpp
    ${SCENE_DIR}/src/Components/OrbitComponent.cpp
    ${SCENE_DIR}/src/Components/FpsComponent.cpp
    ${SCENE_DIR}/src/Components/MayaComponent.cpp
    ${SCENE_DIR}/src/Components/SkeletalAnimatorComponent.cpp
    ${SCENE_DIR}/src/Components/BoneAttachment.cpp
    ${SCENE_DIR}/src/MeshManager.cpp
    ${SCENE_DIR}/src/SkeletalMesh.cpp
    ${SCENE_DIR}/src/MeshUtils.cpp
    ${SCENE_DIR}/src/Loaders/OgreMeshReader.cpp
    ${SCENE_DIR}/src/Loaders/WavefrontObjReader.cpp
    ${SCENE_DIR}/src/Loaders/MCFReader.cpp
    ${SCENE_DIR}/src/Loaders/MCFWriter.cpp
    ${SCENE_DIR}/src/Animation/Skeleton.cpp
    ${SCENE_DIR}/src/Animation/AnimationClip.cpp
    ${SCENE_DIR}/src/Animation/AnimationPlayer.cpp
    ${SCENE_DIR}/src/Lighting/LightCuller.cpp
    ${SCENE_DIR}/src/Primitives/MeshPrimitives.cpp
    ${SCENE_DIR}/src/Scene.cpp
    ${SCENE_DIR}/src/SceneShadows.cpp
    ${SCENE_DIR}/src/SceneOctree.cpp
    ${SCENE_DIR}/src/SceneSerializer.cpp
    ${SCENE_DIR}/src/MaterialSerializer.cpp
)
target_include_directories(AuroraScene PUBLIC
    ${SCENE_DIR}/include
    ${PLATFORM_INCLUDE_DIR}
    ${SDL2_INCLUDE_DIRS}
)
target_include_directories(AuroraScene PRIVATE
    ${SCENE_DIR}/src
)
target_link_libraries(AuroraScene Aurora AuroraPlatform)

# Component subclasses self-register with ComponentTypeRegistry via a static
# initializer in their own .cpp (AURORA_REGISTER_COMPONENT, see
# ComponentRegistration.h) - the whole point being that adding a new
# component never touches a central list. Static libraries only pull in the
# .o files that resolve some other symbol reference though, so a component
# only ever used through inline header calls (no out-of-line symbol any demo
# references) gets silently dropped, registrar and all. --whole-archive
# forces every AuroraScene .o (and therefore every registrar) into the link
# regardless, which is what makes the self-registration actually reliable.
if(CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
    set(AURORA_SCENE_WHOLE_ARCHIVE -Wl,--whole-archive AuroraScene -Wl,--no-whole-archive)
else()
    set(AURORA_SCENE_WHOLE_ARCHIVE AuroraScene)
endif()

add_executable(SceneSmokeTest
    ${SCENE_DIR}/tests/scene_smoke_test.cpp
)
target_link_libraries(SceneSmokeTest ${AURORA_SCENE_WHOLE_ARCHIVE} Aurora)

# Optional: install engine
if(AURORA_INSTALL)
    install(TARGETS Aurora ARCHIVE DESTINATION lib)
    install(DIRECTORY ${RENDER_INCLUDE_DIR}/Aurora DESTINATION include)
endif()

# GUISmokeTest - non-interactive Aurora::UI logic checks (id lookup,
# ElementType tags, Menu/Toolbar z-order, context-menu open/close, text
# alignment math). Same check()/gFailures convention as ByteArraySmokeTest/
# SceneSmokeTest. Still opens a real window - Environment/Skin need a live
# GL context to build the font atlas - but runs no render loop and needs no
# human interaction.
add_executable(GUISmokeTest
    ${UI_DIR}/tests/gui_smoke_test.cpp
)
target_link_libraries(GUISmokeTest Aurora AuroraPlatform AuroraUI)

# RenderPipelineDemo - one scene, one material asset, two strict techniques.
# Press T to switch between Forward and Deferred/G-buffer rendering.
# Rebuilt on Aurora::Platform::Device + Scene (CameraComponent/
# FreeFlyComponent, like RenderShadowDemo) instead of the old Demos/Common
# Camera/CameraMan classes.
set(RENDER_PIPELINE_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/RenderPipelineDemo)
add_executable(RenderPipelineDemo
    ${RENDER_PIPELINE_DEMO_DIR}/src/main.cpp
)
target_include_directories(RenderPipelineDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(RenderPipelineDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(RenderPipelineDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# FresnelDemo - planar water reflection/refraction (modeled after the real
# Ogre SDK Fresnel sample), on the same Device/Scene stack as RenderPipelineDemo.
set(FRESNEL_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/FresnelDemo)
add_executable(FresnelDemo
    ${FRESNEL_DEMO_DIR}/src/main.cpp
)
target_include_directories(FresnelDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(FresnelDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(FresnelDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# OceanDemo - the Ogre SDK Ocean sample: GPU-Gems sine-wave water with a
# cube-map reflection (no RTT), plus a skybox from the same cube.
set(OCEAN_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/OceanDemo)
add_executable(OceanDemo
    ${OCEAN_DEMO_DIR}/src/main.cpp
)
target_include_directories(OceanDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(OceanDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(OceanDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# CharacterDemo - Sinbad (skinned + animated) from MCF v2.00, materials
# resolved from the sibling sinbad.materials.json. Test bed for skeleton +
# shadows.
set(CHARACTER_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CharacterDemo)
add_executable(CharacterDemo
    ${CHARACTER_DEMO_DIR}/src/main.cpp
)
target_include_directories(CharacterDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(CharacterDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(CharacterDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# SponzaDemo - o cenário padrão da indústria para testar iluminação: 25
# materiais com normal maps autorados, gerados do .mtl.
set(SPONZA_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/SponzaDemo)
add_executable(SponzaDemo
    ${SPONZA_DEMO_DIR}/src/main.cpp
)
target_include_directories(SponzaDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(SponzaDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(SponzaDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# CascadeShadowDemo - banco de ensaio das cascade shadow maps: um plano
# grande e vazio com objectos espalhados até ao alcance da vista, e todos os
# knobs (bias, fit, lambda, resolução, nº de cascatas) ligados a teclas.
set(CASCADE_SHADOW_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CascadeShadowDemo)
add_executable(CascadeShadowDemo
    ${CASCADE_SHADOW_DEMO_DIR}/src/main.cpp
)
target_include_directories(CascadeShadowDemo PRIVATE
    ${SCENE_DIR}/src
)
target_compile_definitions(CascadeShadowDemo PRIVATE
    AURORA_ENGINE_ASSET_DIR="${CMAKE_CURRENT_SOURCE_DIR}/assets"
)
target_link_libraries(CascadeShadowDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# GuiDemo - banco de ensaio visual do Aurora::UI. Ao contrario do
# GUISmokeTest (logica, sem render loop e sem interaccao), isto monta o
# chrome completo e abre varias janelas ao mesmo tempo, cada uma com um grupo
# de widgets, para se poder clicar/arrastar/redimensionar e ver o resultado.
# O primeiro argumento escolhe o Skin (classic/metallic/burning/dark).
set(GUI_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/GuiDemo)
add_executable(GuiDemo
    ${GUI_DEMO_DIR}/src/main.cpp
)
target_link_libraries(GuiDemo Aurora AuroraPlatform AuroraUI)

# PBRSceneDemo, RenderShadowDemo, DeferredShadowDemo - deprecated, moved to
# Demos/Deprecated/ (still SDLPlatformWindow-based, not ported to Device
# yet). No CMake targets until they're migrated.
