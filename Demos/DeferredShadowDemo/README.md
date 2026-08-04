# DeferredShadowDemo

Validates the shared cascaded-shadow path in deferred rendering.

- `Scene::updateShadowMaps()` renders the directional sun into four 2048²
  cascade layers using the existing caster culling and skinning path.
- The deferred directional fullscreen pass reconstructs world position from
  depth and samples the same CSM used by Forward materials.
- Six moving point lights remain independent, unshadowed effect lights.
- Materials carry both Forward and strict G-buffer techniques.
- Eight cloned material variants prove that both techniques preserve distinct
  surface albedos instead of relying on coloured lights to tint grey objects.
- Forward and Deferred share a Cook-Torrance GGX metallic/roughness BRDF.
- The grid covers dielectric, metal, glossy, rough and HDR-emissive surfaces.
- The PBR G-buffer stores albedo+metallic, normal+roughness and emissive+AO
  in three explicit MRT attachments; CSM remains directional-sun only.
- Startup precomputes an HDR environment cubemap, diffuse irradiance,
  roughness-prefiltered reflections and the split-sum BRDF LUT on the GPU.

Controls:

- WASD and right mouse: fly camera.
- `L`: pause/resume sun rotation.
- `C`: show the selected cascade colours without ambient/local-light noise.
- `I`: compare image-based lighting with the ambient fallback.
- `P` / `O`: decrease/increase the CSM constant-bias scale.
