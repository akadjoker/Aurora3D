# Aurora Engine

Small OpenGL 3.3 rendering engine built for learning, Ogre3D architecture but written from scratch .

## Structure

```
Render/
  include/Aurora/   Public render headers
  src/              Render implementation (static library)
Demos/Grass/        Grass demo executable
extern/             glad, glm, stb_image (self-contained)
build/              CMake build directory
```

## Core modules

- `Aurora::Log`       - platform independent logging (printf-style, no std::cout)
- `Aurora::File`      - read files as byte/text buffers using plain C FILE*
- `HardwareVertexBuffer` / `HardwareIndexBuffer` - Aurora-style GPU buffers
- `VertexDeclaration` / `VertexData` / `IndexData` - vertex layout and bindings
- `Mesh` / `SubMesh` / `MeshManager` - mesh containers
- `GpuProgram` / `GpuProgramManager` - GLSL shaders
- `Texture` / `TextureManager` - 2D / depth textures via stb_image
- `Material` / `Technique` / `Pass` - material system in code
- `RenderSystem` - SDL2 + OpenGL 3.3 context, state cache, uniform helpers
- `GLStateCacheManager` - minimise redundant OpenGL state changes
- `DepthBuffer` - FBO with colour + depth (renderbuffer or texture)
- `HardwareOcclusionQuery` - GL_SAMPLES_PASSED occlusion queries

## Build

```bash
cd /GrassSDL
cmake -S . -B build
cmake --build build
./build/GrassDemo
```

Outputs:

- `build/libAurora.a` - static engine library
- `build/GrassDemo` - grass demo executable

## Regenerating `extern/glad` (optional)

```bash
python3 -m venv tools/venv
tools/venv/bin/pip install glad
tools/venv/bin/glad --profile core --api gl=3.3 --generator c --spec gl \
    --out-path extern/glad --reproducible --local-files
```

`extern/glm` and `extern/stb_image.h` are downloaded release snapshots.
