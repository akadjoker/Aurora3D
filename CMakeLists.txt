cmake_minimum_required(VERSION 3.10)
project(Aurora)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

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

set(RENDER_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Render)
set(RENDER_INCLUDE_DIR ${RENDER_DIR}/include)
set(PLATFORM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Platform)
set(PLATFORM_INCLUDE_DIR ${PLATFORM_DIR}/include)
set(GLAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad)
set(GLM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glm)
set(MINIZ_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/miniz)

include_directories(
    ${RENDER_INCLUDE_DIR}
    ${GLAD_DIR}
    ${GLM_DIR}
    ${MINIZ_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/extern
)

# Aurora render library - pure OpenGL, knows nothing about SDL/windowing.
set(RENDER_SOURCES
    ${RENDER_DIR}/src/HardwareBuffer.cpp
    ${RENDER_DIR}/src/VertexDeclaration.cpp
    ${RENDER_DIR}/src/VertexData.cpp
    ${RENDER_DIR}/src/Mesh.cpp
    ${RENDER_DIR}/src/MeshUtils.cpp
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
    ${RENDER_DIR}/src/FileSystem.cpp
    ${RENDER_DIR}/src/ZipArchive.cpp
    ${RENDER_DIR}/src/Log.cpp
    ${RENDER_DIR}/src/Batch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad/glad.c
    ${MINIZ_DIR}/miniz.c
)

add_library(Aurora STATIC ${RENDER_SOURCES})

target_compile_definitions(Aurora PRIVATE AURORA_GL_DESKTOP)

target_link_libraries(Aurora
    ${OPENGL_LIBRARIES}
    dl
)

# Aurora Platform library - the only place in the project that includes SDL2.
add_library(AuroraPlatform STATIC
    ${PLATFORM_DIR}/src/SDL/SDLPlatformWindow.cpp
    ${PLATFORM_DIR}/src/SDL/Input.cpp
    ${PLATFORM_DIR}/src/SDL/SDLFileSystem.cpp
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
target_include_directories(AuroraPlatform PRIVATE ${SDL2_INCLUDE_DIRS})

 
set(DEMO_COMMON_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/Common)
add_library(AuroraDemoCommon STATIC
    ${DEMO_COMMON_DIR}/src/CameraMan.cpp
    ${DEMO_COMMON_DIR}/src/Camera.cpp
)
target_include_directories(AuroraDemoCommon PUBLIC
    ${DEMO_COMMON_DIR}/include
)
target_link_libraries(AuroraDemoCommon Aurora AuroraPlatform)

# Grass demo
set(GRASS_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/Grass)
add_executable(GrassDemo
    ${GRASS_DEMO_DIR}/src/main.cpp
    ${GRASS_DEMO_DIR}/src/GrassApp.cpp
)

target_include_directories(GrassDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)

target_link_libraries(GrassDemo Aurora AuroraPlatform AuroraDemoCommon)

# Copy shaders to the demo build directory
add_custom_command(TARGET GrassDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${GRASS_DEMO_DIR}/shaders $<TARGET_FILE_DIR:GrassDemo>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${GRASS_DEMO_DIR}/textures $<TARGET_FILE_DIR:GrassDemo>/textures
)

# Optional: install engine + demo
if(AURORA_INSTALL)
    install(TARGETS Aurora ARCHIVE DESTINATION lib)
    install(TARGETS GrassDemo RUNTIME DESTINATION bin)
    install(DIRECTORY ${RENDER_INCLUDE_DIR}/Aurora DESTINATION include)
    install(DIRECTORY ${GRASS_DEMO_DIR}/shaders DESTINATION bin)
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

# MeshAttribsTest demo - sanity-checks VES_BLEND_WEIGHTS/VES_BLEND_INDICES
# coexisting with every other vertex semantic in the render pipeline.
set(MESHATTRIBSTEST_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/MeshAttribsTest)
add_executable(MeshAttribsTest
    ${MESHATTRIBSTEST_DEMO_DIR}/src/main.cpp
)
target_include_directories(MeshAttribsTest PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(MeshAttribsTest Aurora AuroraPlatform AuroraDemoCommon)

# MirrorPoolDemo - RenderTexture + projective texturing reflection
set(MIRRORPOOL_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/MirrorPool)
add_executable(MirrorPoolDemo
    ${MIRRORPOOL_DEMO_DIR}/src/main.cpp
)
target_include_directories(MirrorPoolDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(MirrorPoolDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET MirrorPoolDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${MIRRORPOOL_DEMO_DIR}/shaders $<TARGET_FILE_DIR:MirrorPoolDemo>/shaders
)

# MirrorRTTDemo - RenderTexture as a security-camera monitor
set(MIRRORRTT_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/MirrorRTT)
add_executable(MirrorRTTDemo
    ${MIRRORRTT_DEMO_DIR}/src/main.cpp
)
target_include_directories(MirrorRTTDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(MirrorRTTDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET MirrorRTTDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${MIRRORRTT_DEMO_DIR}/shaders $<TARGET_FILE_DIR:MirrorRTTDemo>/shaders
)

# ShadowLightDemo - Light + shadow mapping via depth RenderTexture
set(SHADOWLIGHT_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/ShadowLight)
add_executable(ShadowLightDemo
    ${SHADOWLIGHT_DEMO_DIR}/src/main.cpp
)
target_include_directories(ShadowLightDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(ShadowLightDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET ShadowLightDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${SHADOWLIGHT_DEMO_DIR}/shaders $<TARGET_FILE_DIR:ShadowLightDemo>/shaders
)

# PortalOcclusionDemo - HardwareOcclusionQuery
set(PORTALOCCLUSION_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/PortalOcclusion)
add_executable(PortalOcclusionDemo
    ${PORTALOCCLUSION_DEMO_DIR}/src/main.cpp
)
target_include_directories(PortalOcclusionDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(PortalOcclusionDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET PortalOcclusionDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${PORTALOCCLUSION_DEMO_DIR}/shaders $<TARGET_FILE_DIR:PortalOcclusionDemo>/shaders
)

# StainedGlassDemo - RenderQueue + multi-pass transparent materials
set(STAINEDGLASS_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/StainedGlass)
add_executable(StainedGlassDemo
    ${STAINEDGLASS_DEMO_DIR}/src/main.cpp
)
target_include_directories(StainedGlassDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(StainedGlassDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET StainedGlassDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${STAINEDGLASS_DEMO_DIR}/shaders $<TARGET_FILE_DIR:StainedGlassDemo>/shaders
)

# InstancingGrassDemo - RenderSystem::renderSubMeshInstanced() stress test
set(INSTANCINGGRASS_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/InstancingGrass)
add_executable(InstancingGrassDemo
    ${INSTANCINGGRASS_DEMO_DIR}/src/main.cpp
)
target_include_directories(InstancingGrassDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(InstancingGrassDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET InstancingGrassDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${INSTANCINGGRASS_DEMO_DIR}/shaders $<TARGET_FILE_DIR:InstancingGrassDemo>/shaders
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${INSTANCINGGRASS_DEMO_DIR}/textures $<TARGET_FILE_DIR:InstancingGrassDemo>/textures
)

# ManyLightsDemo - real Aurora::Light / ACT_LIGHT_* auto-constant stress test
set(MANYLIGHTS_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/ManyLights)
add_executable(ManyLightsDemo
    ${MANYLIGHTS_DEMO_DIR}/src/main.cpp
)
target_include_directories(ManyLightsDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(ManyLightsDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET ManyLightsDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${MANYLIGHTS_DEMO_DIR}/shaders $<TARGET_FILE_DIR:ManyLightsDemo>/shaders
)

# PipelineCompareDemo - ForwardPipeline vs DeferredPipeline, live toggle
set(PIPELINECOMPARE_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/PipelineCompare)
add_executable(PipelineCompareDemo
    ${PIPELINECOMPARE_DEMO_DIR}/src/main.cpp
)
target_include_directories(PipelineCompareDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(PipelineCompareDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET PipelineCompareDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${PIPELINECOMPARE_DEMO_DIR}/shaders $<TARGET_FILE_DIR:PipelineCompareDemo>/shaders
)

# LightShaftsDemo - GPU Gems 3 god rays via radial blur from occluder mask
set(LIGHTSHAFTS_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/LightShafts)
add_executable(LightShaftsDemo
    ${LIGHTSHAFTS_DEMO_DIR}/src/main.cpp
)
target_include_directories(LightShaftsDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(LightShaftsDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET LightShaftsDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${LIGHTSHAFTS_DEMO_DIR}/shaders $<TARGET_FILE_DIR:LightShaftsDemo>/shaders
)

# NormalMapDemo - tangent-space normal mapping, exercises generateTangents() + TBN shader path
set(NORMALMAP_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/NormalMap)
add_executable(NormalMapDemo
    ${NORMALMAP_DEMO_DIR}/src/main.cpp
)
target_include_directories(NormalMapDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(NormalMapDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET NormalMapDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${NORMALMAP_DEMO_DIR}/shaders $<TARGET_FILE_DIR:NormalMapDemo>/shaders
)

# StencilShadowDemo - CPU shadow volumes + z-pass stencil algorithm
set(STENCILSHADOW_DEMO_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Demos/StencilShadow)
add_executable(StencilShadowDemo
    ${STENCILSHADOW_DEMO_DIR}/src/main.cpp
)
target_include_directories(StencilShadowDemo PRIVATE
    ${PLATFORM_DIR}/src/SDL
    ${SDL2_INCLUDE_DIRS}
)
target_link_libraries(StencilShadowDemo Aurora AuroraPlatform AuroraDemoCommon)
add_custom_command(TARGET StencilShadowDemo POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_directory
    ${STENCILSHADOW_DEMO_DIR}/shaders $<TARGET_FILE_DIR:StencilShadowDemo>/shaders
)
