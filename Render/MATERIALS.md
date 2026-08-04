# Material techniques

Aurora materials separate a material's surface identity from the render pass
that consumes it. A single material may provide one technique for each scheme:

- `forward` for opaque or transparent forward rendering;
- `gbuffer` for deferred geometry output;
- `depth_only` for depth pre-passes;
- `shadow` for shadow-map rendering;
- `picking` for editor object IDs;
- `default` only for generic internal passes that do not belong to a scene pipeline.

There is one technique per scheme. This keeps selection deterministic. If the
engine later needs hardware or quality variants, that selection must be added
explicitly instead of depending on declaration order.

## JSON format

Legacy scene files with a top-level `passes` array are migrated to a `forward`
technique. Multi-pipeline materials use `techniques`:

```json
{
  "name": "Stone",
  "cast_shadows": true,
  "receive_shadows": true,
  "techniques": [
    {
      "name": "stone_forward",
      "scheme": "forward",
      "passes": [
        {
          "vertex_program": { "name": "pbr_vs", "file": "shaders/pbr.vert" },
          "fragment_program": { "name": "pbr_fs", "file": "shaders/pbr.frag" }
        }
      ]
    },
    {
      "name": "stone_gbuffer",
      "scheme": "gbuffer",
      "passes": [
        {
          "vertex_program": { "name": "gbuffer_vs", "file": "shaders/gbuffer.vert" },
          "fragment_program": { "name": "gbuffer_fs", "file": "shaders/gbuffer.frag" }
        }
      ]
    }
  ]
}
```

The forward renderer asks for `SCHEME_FORWARD`; the deferred geometry pass asks
for `SCHEME_GBUFFER`. Both lookups are strict. A missing technique skips that
draw instead of executing an incompatible shader in the wrong render pass.

## PBR surface contract

The built-in PBR shaders use the metallic/roughness workflow. Forward and
G-buffer techniques of the same material must provide the same named values:

- `uAlbedo`/`uColor`: linear base colour;
- `uMetallic`: `0` for dielectrics, `1` for metals;
- `uRoughness`: perceptual roughness clamped to at least `0.045`;
- `uAO`: ambient-occlusion multiplier (direct light is unaffected);
- `uEmissive`: linear HDR emission colour.

Optional texture samplers use `uColorTex`, `uNormalTex`,
`uMetallicRoughnessTex` (G=roughness, B=metallic), `uAOTex` (R), and
`uEmissiveTex` (RGB). `RenderSystem` derives every matching `uUse*Tex` flag
from the pass bindings, so tools only add/remove texture units.

Named constants already round-trip through `MaterialSerializer`, so these
properties require no special JSON schema. Deferred stores them as three MRTs:
`albedo.rgb + metallic`, `normal.xyz + roughness`, and
`emissive.rgb + AO`. Direct lighting uses the same Cook-Torrance GGX BRDF in
Forward and Deferred; the IBL stage below supplies physically based indirect
diffuse and specular lighting to both paths.

## Image-based lighting

`ImageBasedLighting::create()` converts one linear HDR equirectangular texture
into an environment cubemap, a diffuse irradiance cubemap, a GGX-prefiltered
specular mip chain, and a split-sum BRDF LUT. This is an explicit startup or
editor-bake operation; normal frames only sample the finished textures.

Attach the result with `RenderSystem::setImageBasedLighting()`. Forward and
Deferred then consume the same probe automatically. Passing `nullptr` restores
the previous ambient-colour fallback, which is also useful for diagnostics.
Units 7–10 are reserved for irradiance, prefiltered reflections, BRDF LUT and
the visible environment; CSM remains on unit 6.
