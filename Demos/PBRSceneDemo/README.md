# PBRSceneDemo

This demo validates the Forward and Deferred PBR material paths with the Sponza scene.

On the first run it imports `assets/models/sponza/sponza.obj` and its MTL, generates
missing tangents, then writes:

- `assets/models/sponza/sponza.mcf` — Aurora's cached binary mesh.
- `assets/materials/sponza/*.material.json` — one editable material per MTL material.

Later runs load the MCF and JSON files directly. Delete `sponza.mcf` to force a fresh
OBJ import. Material JSON can be edited independently; for cut-out or translucent
parts, add the required `blend` state to both Forward and GBuffer passes.

Controls: `T` switches between Forward and Deferred. Camera controls are shared with
the other Aurora demos.
