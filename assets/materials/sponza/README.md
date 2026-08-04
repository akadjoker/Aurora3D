# Sponza materials

`PBRSceneDemo` writes one `.material.json` file here for each material found
in `models/sponza/sponza.mtl` the first time the scene is imported. Later runs
load these Aurora materials directly, so renderer settings can be edited
without changing the OBJ importer or demo code.

This is also where scene-specific fixes belong. For example, vase foliage and
curtain materials can opt into blending once the transparent Forward pass is
enabled, while stone/brick materials remain opaque.
