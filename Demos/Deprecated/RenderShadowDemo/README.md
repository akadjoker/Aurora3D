# RenderShadowDemo

Focused validation of Aurora's existing cascaded-shadow path.

- 81 boxes and the ground are created by `Scene::MeshManager`.
- The directional sun casts four 2048x2048 CSM cascades.
- Six moving point lights exercise the normal per-object light selection and
  remain unshadowed; positional-light shadows belong to the future shadow
  atlas, not the sun's cascade array.
- Shadow caster collection, cascade fitting, culling, skinning palettes and
  receiver uniforms all use the existing `Scene`/`RenderSystem` code paths.

Controls: WASD and right mouse to fly; `L` pauses/resumes sun rotation.
