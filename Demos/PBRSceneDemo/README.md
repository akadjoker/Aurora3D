# PBRSceneDemo

This demo validates the Forward and Deferred PBR material paths with the Sponza scene.

On the first run it imports `assets/models/sponza/sponza.obj` and its MTL, generates
missing tangents, then writes:

- `assets/models/sponza/sponza.mcf` — Aurora's cached binary mesh.
- `assets/models/sponza/sponza.materials.json` — one editable library containing every material slot.

Later runs load the MCF and companion JSON directly. Delete both cache files to force
a fresh OBJ/MTL import. The material library can be edited independently; for cut-out
or translucent parts, add the required `blend` state to both Forward and GBuffer passes.

Controls: `T` switches between Forward and Deferred. Camera controls are shared with
the other Aurora demos.
