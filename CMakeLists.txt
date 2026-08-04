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
    ${RENDER_DIR}/src/HardwareOcclusionQuery.cpp
    ${RENDER_DIR}/src/GLStateCacheManager.cpp
    ${RENDER_DIR}/src/DepthBuffer.cpp
    ${RENDER_DIR}/src/RenderTexture.cpp
    ${RENDER_DIR}/src/GBuffer.cpp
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
    ${PLATFORM_DIR}/src/SDL/SDLPlatformWindow.cpp
    ${PLATFORM_DIR}/src/SDL/Input.cpp
    ${PLATFORM_DIR}/src/SDL/SDLFileSystem.cpp
    ${PLATFORM_DIR}/src/SDL/SDLClipboardProvider.cpp
    ${PLATFORM_DIR}/src/SDL/Timer.cpp
    ${PLATFORM_DIR}/src/WindowRenderTarget.cpp
    ${PLATFORM_DIR}/src/GuiInputBridge.cpp
)

target_include_directories(AuroraPlatform PUBLIC
    ${PLATFORM_INCLUDE_DIR}
)
# SDLClipboardProvider implements Aurora::UI::ClipboardProvider (header-only
# interface) — no link dependency on AuroraUI needed, just the include path.
target_include_directories(AuroraPlatform PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/GUI/include)

target_link_libraries(AuroraPlatform
    Aurora
    ${SDL2_LIBRARIES}
    ${OPENGL_LIBRARIES}
)
target_include_directories(AuroraPlatform PRIVATE ${SDL2_INCLUDE_DIRS})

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
target_link_libraries(AuroraUI Aurora)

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
    ${SCENE_DIR}/src/Animation/Skeleton.cpp
    ${SCENE_DIR}/src/Animation/AnimationClip.cpp
    ${SCENE_DIR}/src/Animation/AnimationPlayer.cpp
    ${SCENE_DIR}/src/Lighting/LightCuller.cpp
    ${SCENE_DIR}/src/Primitives/MeshPrimitives.cpp
    ${SCENE_DIR}/src/Scene.cpp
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

set(DEMO_COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/Common)
add_library(AuroraDemoCommon STATIC
    ${DEMO_COMMON_DIR}/src/CameraMan.cpp
    ${DEMO_COMMON_DIR}/src/Camera.cpp
)
target_include_directories(AuroraDemoCommon PUBLIC
    ${DEMO_COMMON_DIR}/include
)
target_link_libraries(AuroraDemoCommon Aurora AuroraPlatform)

# Optional: install engine
if(AURORA_INSTALL)
    install(TARGETS Aurora ARCHIVE DESTINATION lib)
    install(DIRECTORY ${RENDER_INCLUDE_DIR}/Aurora DESTINATION include)
endif()

# BatchTest demo - exercises BatchRenderer: 3D grid/shapes + 2D HUD
set(BATCHTEST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/BatchTest)
add_executable(BatchTest
    ${BATCHTEST_DEMO_DIR}/src/main.cpp
)
target_include_directories(BatchTest PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(BatchTest Aurora AuroraPlatform AuroraDemoCommon)

# CSMArrayTest - Fase 1 smoke test for cascaded-shadow-map infrastructure:
# GL_TEXTURE_2D_ARRAY + glFramebufferTextureLayer attach + sampler2DArray
# read-back, in isolation from any shadow-mapping logic.
set(CSMARRAYTEST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CSMArrayTest)
add_executable(CSMArrayTest
    ${CSMARRAYTEST_DEMO_DIR}/src/main.cpp
)
target_include_directories(CSMArrayTest PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(CSMArrayTest Aurora AuroraPlatform)

# CSMFitDebug - Fase 2 test for CascadedShadowMap: validates
# PSSMSplitCalculator's formula against a printed reference and visualizes
# FocusedShadowCameraSetup's fitted ortho box per cascade as wireframe.
set(CSMFITDEBUG_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CSMFitDebug)
add_executable(CSMFitDebug
    ${CSMFITDEBUG_DEMO_DIR}/src/main.cpp
)
target_include_directories(CSMFitDebug PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(CSMFitDebug Aurora AuroraPlatform AuroraDemoCommon)

# CSMSceneTest - Fase 3 end-to-end test: real Scene::updateShadowMaps() +
# CascadedShadowMap + ForwardPipeline, ground + boxes lit and shadowed by a
# directional light through an actual sampler2DArrayShadow depth texture.
set(CSMSCENETEST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CSMSceneTest)
add_executable(CSMSceneTest
    ${CSMSCENETEST_DEMO_DIR}/src/main.cpp
)
target_include_directories(CSMSceneTest PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(CSMSceneTest Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# GUIDemo - first test of Aurora::UI
set(GUI_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/GUI)
add_executable(GUIDemo
    ${GUI_DEMO_DIR}/src/main.cpp
)
target_include_directories(GUIDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(GUIDemo Aurora AuroraPlatform AuroraUI)

# GUISmokeTest - non-interactive Aurora::UI logic checks (id lookup,
# ElementType tags, Menu/Toolbar z-order, context-menu open/close, text
# alignment math). Same check()/gFailures convention as ByteArraySmokeTest/
# SceneSmokeTest. Still opens a real window - Environment/Skin need a live
# GL context to build the font atlas - but runs no render loop and needs no
# human interaction.
add_executable(GUISmokeTest
    ${UI_DIR}/tests/gui_smoke_test.cpp
)
target_include_directories(GUISmokeTest PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(GUISmokeTest Aurora AuroraPlatform AuroraUI)

# scene_demo_basics - runtime smoke test for GameObject/Component/Scene
set(SCENEDEMOBASICS_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/SceneDemoBasics)
add_executable(scene_demo_basics
    ${SCENEDEMOBASICS_DIR}/src/main.cpp
)
target_include_directories(scene_demo_basics PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(scene_demo_basics Aurora AuroraPlatform AuroraScene)

# SceneSerializeDemo - proves SceneSerializer (GameObject/Component -> JSON
# and back) by building a scene in code, saving it, then rendering a second
# Scene reloaded purely from that saved file.
set(SCENESERIALIZEDEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/SceneSerializeDemo)
add_executable(SceneSerializeDemo
    ${SCENESERIALIZEDEMO_DIR}/src/main.cpp
)
target_include_directories(SceneSerializeDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(SceneSerializeDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# ShadowsDemo - Ogre's Samples/Shadows scene (column grid + Athene) with
# real GPU-extruded stencil shadow volumes, materials/shaders loaded as
# assets, and Scene-based frustum culling.
set(SHADOWSDEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/ShadowsDemo)
add_executable(ShadowsDemo
    ${SHADOWSDEMO_DIR}/src/main.cpp
)
target_include_directories(ShadowsDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(ShadowsDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# CSShadowsDemo - ShadowsDemo opened up: bigger ground, 9x9 column grid
# instead of 5x5, to judge large-scale stencil shadow behaviour visually.
set(CSSHADOWSDEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/CSShadowsDemo)
add_executable(CSShadowsDemo
    ${CSSHADOWSDEMO_DIR}/src/main.cpp
)
target_include_directories(CSShadowsDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
    ${SCENE_DIR}/src
)
target_link_libraries(CSShadowsDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# MCFTest - headless console verification of the MCF mesh/skeleton/animation
# loader (Scene/src/Loaders/MCFReader) - no window/SDL, just load+sample+
# print, to catch loader bugs before trusting them in a graphical demo.
set(MCFTEST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/MCFTest)
add_executable(MCFTest
    ${MCFTEST_DEMO_DIR}/src/main.cpp
)
target_include_directories(MCFTest PRIVATE
    ${SCENE_DIR}/src
)
target_link_libraries(MCFTest Aurora AuroraScene)

# SandboxDemo - nobiax_modular building kit laid out to match Learning-Game-
# AI-Programming-with-Lua's chapter_1_introduction Sandbox.lua scene (see
# Demos/SandboxDemo/src/main.cpp's own header comment).
set(SANDBOXDEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/SandboxDemo)
add_executable(SandboxDemo
    ${SANDBOXDEMO_DIR}/src/main.cpp
)
target_include_directories(SandboxDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
    ${SCENE_DIR}/src
)
target_link_libraries(SandboxDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# SponzaDemo - real Wavefront .obj level (Crytek Sponza) through the CSM
# pipeline, stress-testing WavefrontObjReader + texturing against a big
# multi-material mesh instead of the small procedural/column scenes.
set(SPONZADEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/SponzaDemo)
add_executable(SponzaDemo
    ${SPONZADEMO_DIR}/src/main.cpp
)
target_include_directories(SponzaDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(SponzaDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})

# PowerplantDemo - second big multi-material .obj stress test (UNC
# Powerplant), same CSM pipeline as SponzaDemo, for A/B comparison against a
# second real-world scene instead of just Sponza.
set(POWERPLANTDEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/PowerplantDemo)
add_executable(PowerplantDemo
    ${POWERPLANTDEMO_DIR}/src/main.cpp
)
target_include_directories(PowerplantDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(PowerplantDemo Aurora AuroraPlatform ${AURORA_SCENE_WHOLE_ARCHIVE})
