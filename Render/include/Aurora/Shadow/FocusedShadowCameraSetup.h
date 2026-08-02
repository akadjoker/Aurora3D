/** ****************************************************************************
  Ports Ogre-Next's FocusedShadowCameraSetup: tightly fits an orthographic
  shadow camera to the intersection of a cascade's view sub-frustum and the
  scene's shadow-caster bounds, so the shadow map's texel density is spent on
  what's actually visible instead of the whole scene.
**************************************************************************** */
#ifndef __Aurora_FocusedShadowCameraSetup_H__
#define __Aurora_FocusedShadowCameraSetup_H__

#include "Aurora/Math.h"

namespace Aurora
{

struct CascadeFitResult
{
    Mat4 viewMatrix;
    Mat4 projMatrix;
    Mat4 viewProjMatrix;

    // World-space bias to apply along the light-space Z axis before the
    // depth comparison (fights shadow acne). See shadow_csm.glsl.
    float constantBias = 0.0f;
    // World-space offset applied along the receiver's geometric normal,
    // scaled by (1-NdotL) in the shader (fights acne on grazing surfaces
    // without the peter-panning a large constant bias would cause).
    float normalOffsetBias = 0.0f;
    // World-space size of one shadow-map texel at this cascade's
    // resolution - drives normal-offset bias magnitude and is exposed for
    // debug HUDs.
    float texelSizeWorldSpace = 0.0f;
};

struct FocusedShadowCameraSetup
{
    // lightDir: direction the light travels (world space, normalized) -
    // same convention as Light::getDirection() for LT_DIRECTIONAL.
    // camFrustumCorners: this cascade's 8 world-space sub-frustum corners,
    // ordered like Frustum::build(view,proj)'s m_corners (0-3 near CCW,
    // 4-7 far CCW, edges 0-4/1-5/2-6/3-7 straight since a perspective
    // frustum's lateral edges are rays from the eye).
    // sceneCasterBounds: world-space AABB of geometry tagged as a shadow
    // caster. Pass a degenerate box (min==max) when no casters are known
    // yet - fit() then just frames the sub-frustum alone.
    // shadowFarDistance: the CSM's overall far distance (last cascade's
    // split far), used only to scale the auto bias - matches Ogre-Next's
    // light->getShadowFarDistance() usage.
    static CascadeFitResult fit(const Vec3& lightDir,
                                 const Vec3 camFrustumCorners[8],
                                 const BoundingBox& sceneCasterBounds,
                                 int shadowMapResolution,
                                 float shadowFarDistance,
                                 float autoConstantBiasScale = 100.0f,
                                 float autoNormalOffsetBiasScale = 4.0f);

    // Ports the widely-used LearnOpenGL CSM tutorial's getLightSpaceMatrix()
    // (https://learnopengl.com/Guest-Articles/2021/CSM): no caster-box clip,
    // no concentric stabilization - just a tight AABB fit of the exact
    // sub-frustum corners in light space every frame, with the Z range
    // padded by a flat zMultiplier (values off both ends of [minZ, maxZ]
    // get scaled outward, not clipped) to catch casters standing outside
    // the frustum itself, and the X/Y window texel-snapped (LearnOpenGL's
    // own tutorial doesn't snap - a known gap in that base version) to
    // avoid shimmer as the camera moves. This is the confirmed-working
    // default (see Scene::ShadowFitMode) - fit() above is kept only for
    // comparison, its own auto-scaled bias caused a visible seam/ghost at
    // every cascade split that this simpler algorithm doesn't have.
    static CascadeFitResult fitSimple(const Vec3& lightDir,
                                      const Vec3 camFrustumCorners[8],
                                      int shadowMapResolution,
                                      float zMultiplier = 10.0f);
};

} // namespace Aurora

#endif
