cmake_minimum_required(VERSION 3.10)
project(Aurora)

set(CMAKE_CXX_STANDARD 11)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

find_package(SDL2 REQUIRED)
find_package(OpenGL REQUIRED)

set(ENGINE_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Engine)
set(ENGINE_INCLUDE_DIR ${ENGINE_DIR}/include)
set(PLATFORM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/Platform)
set(PLATFORM_INCLUDE_DIR ${PLATFORM_DIR}/include)
set(GLAD_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad)
set(GLM_DIR ${CMAKE_CURRENT_SOURCE_DIR}/extern/glm)

include_directories(
    ${ENGINE_INCLUDE_DIR}
    ${GLAD_DIR}
    ${GLM_DIR}
    ${CMAKE_CURRENT_SOURCE_DIR}/extern
)

# Aurora engine library - pure OpenGL, knows nothing about SDL/windowing.
set(ENGINE_SOURCES
    ${ENGINE_DIR}/src/HardwareBuffer.cpp
    ${ENGINE_DIR}/src/VertexDeclaration.cpp
    ${ENGINE_DIR}/src/VertexData.cpp
    ${ENGINE_DIR}/src/Mesh.cpp
    ${ENGINE_DIR}/src/GpuProgram.cpp
    ${ENGINE_DIR}/src/Texture.cpp
    ${ENGINE_DIR}/src/HardwareOcclusionQuery.cpp
    ${ENGINE_DIR}/src/GLStateCacheManager.cpp
    ${ENGINE_DIR}/src/DepthBuffer.cpp
    ${ENGINE_DIR}/src/RenderTexture.cpp
    ${ENGINE_DIR}/src/Material.cpp
    ${ENGINE_DIR}/src/RenderSystem.cpp
    ${ENGINE_DIR}/src/FileSystem.cpp
    ${ENGINE_DIR}/src/Log.cpp
    ${ENGINE_DIR}/src/Batch.cpp
    ${CMAKE_CURRENT_SOURCE_DIR}/extern/glad/glad.c
)

add_library(Aurora STATIC ${ENGINE_SOURCES})

target_link_libraries(Aurora
    ${OPENGL_LIBRARIES}
    dl
)

# Aurora Platform library - the only place in the project that includes SDL2.
add_library(AuroraPlatform STATIC
    ${PLATFORM_DIR}/src/SDL/SDLPlatformWindow.cpp
    ${PLATFORM_DIR}/src/SDL/Input.cpp
    ${PLATFORM_DIR}/src/SDL/SDLFileSystem.cpp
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
)

# Optional: install engine + demo
if(AURORA_INSTALL)
    install(TARGETS Aurora ARCHIVE DESTINATION lib)
    install(TARGETS GrassDemo RUNTIME DESTINATION bin)
    install(DIRECTORY ${ENGINE_INCLUDE_DIR}/Aurora DESTINATION include)
    install(DIRECTORY ${GRASS_DEMO_DIR}/shaders DESTINATION bin)
endif()
