# Material techniques

Aurora materials separate a material's surface identity from the render pass
that consumes it. A single material may provide one technique for each scheme:

- `forward` for opaque or transparent forward rendering;
- `gbuffer` for deferred geometry output;
- `depth_only` for depth pre-passes;
- `shadow` for shadow-map rendering;
- `picking` for editor object IDs;
- `default` for legacy assets and generic passes.

There is one technique per scheme. This keeps selection deterministic. If the
engine later needs hardware or quality variants, that selection must be added
explicitly instead of depending on declaration order.

## JSON format

Legacy files with a top-level `passes` array remain supported and are loaded as
a `default` technique. Multi-pipeline materials use `techniques`:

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
for `SCHEME_GBUFFER`. During migration both may fall back to a legacy default
technique. A strict lookup passes `fallbackToDefault = false`, preventing an
incompatible shader from being executed in the wrong render pass.
