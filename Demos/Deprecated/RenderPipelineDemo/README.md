# RenderPipelineDemo

This is the single visual demo for the current renderer architecture.

It deliberately builds one `PipelineMaterial` with two strict techniques:

- `SCHEME_FORWARD` uses `lit.vert` / `lit.frag`;
- `SCHEME_GBUFFER` uses `gbuffer.vert` / `gbuffer.frag`.

Both pipelines render the same `RenderQueue`; the demo never swaps material
objects. Press `T` to switch between Forward and Deferred. Use WASD plus Q/E
to move and hold the camera look button to rotate the view.

Both techniques use the same metallic/roughness Cook-Torrance GGX BRDF. The
deferred path writes three explicit PBR MRT attachments rather than deriving
surface properties from light colour.

Build and run from the repository root:

```sh
cmake -S . -B build -DCMAKE_BUILD_TYPE=Debug
cmake --build build --target RenderPipelineDemo -j
./bin/RenderPipelineDemo
```

The shader directory is compiled into the demo target, so it does not depend
on the process working directory. The overlay should always report the active
pipeline and confirm that a single material owns both techniques.
