/** ****************************************************************************
  FocusedShadowCameraSetup implementation - two fitting algorithms
  (Scene::ShadowFitMode picks one per cascade):
    - fit(): ports Ogre-Next's OgreShadowCameraSetupFocused.cpp - tightest
      possible window, but its auto-scaled bias visibly disagrees between
      adjacent cascades (see its own comment below). Kept for comparison,
      not the default.
    - fitSimple(): the confirmed-working default - see its own comment.

  Ogre-Next's ConcentricShadowCameraSetup was also ported and tried here at
  one point (fixed-size window centered on the viewer, meant to kill
  "shadow swimming" from fit()'s per-frame refit) but was dropped entirely:
  it didn't resolve the cross-cascade artifact fit() has either, and
  fitSimple() below turned out both simpler and to not need it.

  fit()'s own algorithm:
    1. Transform the caster box's 8 corners into light space and clip that
       convex hexahedron against the camera sub-frustum's light-space AABB
       (X/Y both sides, Z near side only - the far side is deliberately left
       unclipped so casters beyond the visible frustum but between it and
       the light can still cast a shadow into view).
    2. Take the light-space AABB of what's left; that's the tightest ortho
       window that still covers every caster actually relevant to this
       cascade.
    3. Push the shadow camera's near plane back far enough to also cover the
       sub-frustum's own extent (Ogre does this via GL_DEPTH_CLAMP + far-side
       clamping; GLES3.0/WebGL2 have no depth clamp, so this port instead
       widens the fitted range itself - see the Fase 2 plan note).
    4. Snap the camera position to whole shadow-map texels to kill
       sub-pixel shimmer as the view camera moves.
**************************************************************************** */
#include "Aurora/Shadow/FocusedShadowCameraSetup.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace Aurora
{

    namespace
    {

        // A planar convex polygon in 3D (one face of the clipped body).
        struct ClipFace
        {
            std::vector<Vec3> verts;
        };

        // Sutherland-Hodgman clip of a single planar polygon against the half-space
        // f(p) = dot(normal,p) + d <= 0. Any new vertices created by clipping an edge
        // (i.e. points that lie exactly on the cutting plane) are appended to
        // capPoints - collected across every face, they form the new face created by
        // the cut.
        std::vector<Vec3> clipFacePolygon(const std::vector<Vec3> &poly, const Vec3 &normal, float d,
                                          std::vector<Vec3> &capPoints)
        {
            std::vector<Vec3> out;
            const size_t n = poly.size();
            if (n < 3)
                return out;

            for (size_t i = 0; i < n; ++i)
            {
                const Vec3 &cur = poly[i];
                const Vec3 &nxt = poly[(i + 1) % n];
                float fc = normal.dot(cur) + d;
                float fn = normal.dot(nxt) + d;
                bool curIn = fc <= 0.0f;
                bool nxtIn = fn <= 0.0f;

                if (curIn)
                    out.push_back(cur);

                if (curIn != nxtIn)
                {
                    float denom = fc - fn;
                    float t = (std::fabs(denom) > 1e-8f) ? (fc / denom) : 0.0f;
                    Vec3 ip = cur + (nxt - cur) * t;
                    out.push_back(ip);
                    capPoints.push_back(ip);
                }
            }
            return out;
        }

        // Clips every face of 'poly' against one half-space, and - if the plane
        // actually cut through the body - closes the resulting hole with a new cap
        // face built by sorting the cut points angularly around their centroid
        // (valid because they all lie exactly on the cutting plane and the body is
        // convex, so that ordering is the polygon's true winding).
        std::vector<ClipFace> clipPolyhedron(const std::vector<ClipFace> &poly, const Vec3 &normal, float d)
        {
            std::vector<ClipFace> result;
            std::vector<Vec3> capPoints;

            for (const ClipFace &f : poly)
            {
                std::vector<Vec3> clipped = clipFacePolygon(f.verts, normal, d, capPoints);
                if (clipped.size() >= 3)
                    result.push_back(ClipFace{std::move(clipped)});
            }

            if (capPoints.size() >= 3)
            {
                Vec3 centroid(0.0f, 0.0f, 0.0f);
                for (const Vec3 &p : capPoints)
                    centroid += p;
                centroid *= 1.0f / static_cast<float>(capPoints.size());

                Vec3 arbitrary = (std::fabs(normal.x) < 0.9f) ? Vec3(1, 0, 0) : Vec3(0, 1, 0);
                Vec3 u = (arbitrary - normal * normal.dot(arbitrary)).normalized();
                Vec3 v = normal.cross(u);

                std::sort(capPoints.begin(), capPoints.end(), [&](const Vec3 &a, const Vec3 &b)
                          {
            Vec3 da = a - centroid, db = b - centroid;
            return std::atan2(v.dot(da), u.dot(da)) < std::atan2(v.dot(db), u.dot(db)); });
                result.push_back(ClipFace{std::move(capPoints)});
            }

            return result;
        }

        std::vector<ClipFace> makeBoxPolyhedron(const Vec3 p[8])
        {
            // Corner layout: 0-3 = min.z face (CCW from -X-Y), 4-7 = max.z face,
            // p[i+4] directly "above" p[i] (see caller's construction order).
            std::vector<ClipFace> poly;
            auto face = [&](int a, int b, int c, int d)
            {
                poly.push_back(ClipFace{{p[a], p[b], p[c], p[d]}});
            };
            face(0, 1, 2, 3); // z-
            face(4, 7, 6, 5); // z+
            face(0, 4, 5, 1); // y-
            face(3, 2, 6, 7); // y+
            face(0, 3, 7, 4); // x-
            face(1, 5, 6, 2); // x+
            return poly;
        }

        // Ogre-Next's own auto-scaled bias (ported here originally, see git
        // history) turned out to be the root cause of a visible seam/ghost
        // band at every cascade split: it scales normalOffsetBias by *this
        // cascade's own* worldTexelSize, and worldTexelSize swings hugely
        // between a near and a far cascade - so the two cascades disagree by
        // several world units on "where the surface actually is" right at
        // the border they're supposed to agree on, regardless of whether
        // the split is a hard cut or blended.
        //
        // Classic Ogre (OgreMain/Media/RTShaderLib/SGXLib_IntegratedPSSM.glsl,
        // SGX_ComputeShadowFactor_PSSM3) sidesteps this entirely: no
        // per-cascade auto-scaling, no cross-cascade blend either (a plain
        // if/else-if hard cut) - just one small fixed bias, the same for
        // every cascade, tuned once. Ported that approach here instead of
        // trying to make the auto-scaled version behave: every cascade now
        // agrees closely enough at the border that neither a hard cut nor a
        // blend needs to hide a disagreement that no longer exists.
        void computeBiases(float /*orthoSize*/, float worldTexelSize, float /*shadowFarDistance*/,
                           float /*autoConstantBiasScale*/, float /*autoNormalOffsetBiasScale*/,
                           float &outConstantBias, float &outNormalOffsetBias)
        {
            // Normalized [0,1] depth-space bias - same order of magnitude
            // across every cascade regardless of its own texel size.
            outConstantBias = 0.0015f;
            // A couple of texels' worth of world-space offset, capped so a
            // very coarse far cascade still can't push this far past what a
            // fine near cascade would use.
            outNormalOffsetBias = std::min(2.0f * worldTexelSize, 3.0f);
        }

    } // namespace

    CascadeFitResult FocusedShadowCameraSetup::fit(const Vec3 &lightDir,
                                                   const Vec3 camFrustumCorners[8],
                                                   const BoundingBox &sceneCasterBounds,
                                                   int shadowMapResolution,
                                                   float shadowFarDistance,
                                                   float autoConstantBiasScale,
                                                   float autoNormalOffsetBiasScale)
    {
        // ---- Light-space basis (matches Mat4::LookAt's internal s/u/f exactly,
        // so viewMatrix built at the end shares this same rotation). ----
        Vec3 f = lightDir.normalized();
        Vec3 upHint = (std::fabs(f.dot(Vec3(0, 1, 0))) > 0.999f) ? Vec3(0, 0, 1) : Vec3(0, 1, 0);
        Vec3 s = f.cross(upHint).normalized();
        Vec3 u = s.cross(f);

        // Arbitrary but stable reference point to translate around while working
        // in light space - the frustum corners' centroid keeps the numbers small.
        Vec3 eyeRef(0, 0, 0);
        for (int i = 0; i < 8; ++i)
            eyeRef += camFrustumCorners[i];
        eyeRef *= (1.0f / 8.0f);

        auto toLightSpace = [&](const Vec3 &p) -> Vec3
        {
            Vec3 d = p - eyeRef;
            return Vec3(s.dot(d), u.dot(d), -f.dot(d));
        };

        Vec3 frustumLS[8];
        Vec3 minFrustumLS(1e30f, 1e30f, 1e30f), maxFrustumLS(-1e30f, -1e30f, -1e30f);
        for (int i = 0; i < 8; ++i)
        {
            frustumLS[i] = toLightSpace(camFrustumCorners[i]);
            minFrustumLS = minFrustumLS.Min(frustumLS[i]);
            maxFrustumLS = maxFrustumLS.Max(frustumLS[i]);
        }

        Vec3 vMin, vMax;
        bool haveCasters = !(sceneCasterBounds.min == sceneCasterBounds.max);

        if (!haveCasters)
        {
            vMin = minFrustumLS;
            vMax = maxFrustumLS;
        }
        else
        {
            Vec3 worldCorners[8];
            for (u32 i = 0; i < 8; ++i)
                worldCorners[i] = sceneCasterBounds.GetCorner(i);
            Vec3 casterLS[8];
            for (int i = 0; i < 8; ++i)
                casterLS[i] = toLightSpace(worldCorners[i]);

            std::vector<ClipFace> body = makeBoxPolyhedron(casterLS);
            // Keep-half-space predicates f(p)<=0, ported 1:1 from Ogre-Next's
            // plane set (X/Y both sides, Z near side only - see file header).
            body = clipPolyhedron(body, Vec3(-1, 0, 0), minFrustumLS.x);
            body = clipPolyhedron(body, Vec3(1, 0, 0), -maxFrustumLS.x);
            body = clipPolyhedron(body, Vec3(0, -1, 0), minFrustumLS.y);
            body = clipPolyhedron(body, Vec3(0, 1, 0), -maxFrustumLS.y);
            body = clipPolyhedron(body, Vec3(0, 0, -1), minFrustumLS.z);

            bool any = false;
            vMin = Vec3(1e30f, 1e30f, 1e30f);
            vMax = Vec3(-1e30f, -1e30f, -1e30f);
            for (const ClipFace &face : body)
            {
                for (const Vec3 &p : face.verts)
                {
                    vMin = vMin.Min(p);
                    vMax = vMax.Max(p);
                    any = true;
                }
            }

            if (!any)
            {
                // Nothing survived clipping (no caster actually overlaps this
                // cascade) - fall back to framing the sub-frustum alone, same
                // safety net Ogre-Next uses.
                vMin = minFrustumLS;
                vMax = maxFrustumLS;
                vMax.z += 5.0f;
            }
        }

        // ---- Near-side "pancaking" without GL_DEPTH_CLAMP: widen the fitted
        // range to also cover the sub-frustum's own extent on both Z ends
        // instead of relying on hardware clamp (see file header). ----
        vMin.z = std::min(vMin.z, minFrustumLS.z);
        vMax.z = std::max(vMax.z, maxFrustumLS.z);

        const float xyPadding = 1.5f;
        vMin.x -= xyPadding;
        vMin.y -= xyPadding;
        vMax.x += xyPadding;
        vMax.y += xyPadding;

        const float zPadding = 2.0f;
        Vec3 shadowCamLS = (vMin + vMax) * 0.5f;
        shadowCamLS.z = vMax.z + zPadding;

        float worldTexelSizeX = (shadowMapResolution > 0) ? (vMax.x - vMin.x) / static_cast<float>(shadowMapResolution) : 0.0f;
        float worldTexelSizeY = (shadowMapResolution > 0) ? (vMax.y - vMin.y) / static_cast<float>(shadowMapResolution) : 0.0f;
        if (worldTexelSizeX > 1e-8f)
            shadowCamLS.x -= std::fmod(shadowCamLS.x, worldTexelSizeX);
        if (worldTexelSizeY > 1e-8f)
            shadowCamLS.y -= std::fmod(shadowCamLS.y, worldTexelSizeY);

        Vec3 shadowCamWorld = eyeRef + s * shadowCamLS.x + u * shadowCamLS.y - f * shadowCamLS.z;

        CascadeFitResult result;
        result.viewMatrix = Mat4::LookAt(shadowCamWorld, shadowCamWorld + f, upHint);

        float orthoHalfW = (vMax.x - vMin.x) * 0.5f;
        float orthoHalfH = (vMax.y - vMin.y) * 0.5f;
        float nearClip = 1.0f;
        float farClip = std::max((vMax.z - vMin.z) + zPadding, nearClip + 1.0f);
        result.projMatrix = Mat4::Ortho(-orthoHalfW, orthoHalfW, -orthoHalfH, orthoHalfH, nearClip, farClip);
        result.viewProjMatrix = result.projMatrix * result.viewMatrix;

        float orthoSize = std::max(orthoHalfW, orthoHalfH) * 2.0f;
        float worldTexelSize = std::max(worldTexelSizeX, worldTexelSizeY);
        result.texelSizeWorldSpace = worldTexelSize;

        // Ported from Ogre-Next's actual default bias constants (not re-derived):
        //   OgreMain/include/OgreHlmsDatablock.h / OgreHlmsDatablock.cpp:126
        //     mShadowConstantBias(0.01f)                    - per-material base constant bias
        //   OgreMain/include/Compositor/OgreCompositorShadowNodeDef.h:111-114
        //     constantBiasScale(1.0f), normalOffsetBias(168.0f),
        //     autoConstantBiasScale(100.0f), autoNormalOffsetBiasScale(4.0f)
        //   OgreMain/src/Compositor/OgreCompositorShadowNode.cpp (_update / getNormalOffsetBias):
        //     fAutoConstantBiasScale     = 1 + (orthoSize/shadowFarDistance) * autoConstantBiasScale
        //     cameraConstantBiasScale    = constantBiasScale * fAutoConstantBiasScale
        //     finalConstantBias          = mShadowConstantBias * cameraConstantBiasScale
        //     finalNormalOffsetBias      = normalOffsetBias * (1 + (orthoSize/shadowFarDistance) * autoNormalOffsetBiasScale)
        //   Samples/Media/Hlms/Common/Any/ShadowCaster_piece_vs.any:27-37 - finalConstantBias is
        //     added directly to the caster's clip-space Z before the perspective divide (not at
        //     the receiver's sample time, and in NDC [-1,1] space, not window-space [0,1]).
        //   Samples/Media/Hlms/Pbs/Any/Any/ShadowMapping_piece_all.any getNormalOffsetBias():
        //     offset = (1-NdotL) * finalNormalOffsetBias * worldNormal * worldTexelSize
        //
        // This port applies constantBias at the RECEIVER's sample time instead (uv.z - bias in
        // shadow_csm.glsl), in window-space [0,1] depth - functionally equivalent (both just
        // widen the gap the depth compare has to close) but not byte-for-byte the same value
        // Ogre would produce, since NDC-space and window-space differ by the standard *0.5+0.5
        // depth-range remap. Flagged here rather than silently assumed identical. The 20-texel
        // normalOffsetBias base (vs. Ogre's 168) is this port's own empirical cut-down for the
        // same reason - see file header.
        (void)nearClip;
        (void)farClip;
        computeBiases(orthoSize, worldTexelSize, shadowFarDistance, autoConstantBiasScale,
                      autoNormalOffsetBiasScale, result.constantBias, result.normalOffsetBias);

        return result;
    }

    // Ported from https://learnopengl.com/Guest-Articles/2021/CSM's
    // getLightSpaceMatrix()/getFrustumCornersWorldSpace(). Their lightDir is
    // "direction *toward* the light" (eye = center + lightDir); this engine's
    // convention is "direction the light travels" (Light::getDirection()),
    // i.e. the exact opposite, so eye = center - lightDir.normalized() here
    // instead - same resulting view direction (the camera looks along
    // lightDir either way), just keeping this codebase's own sign
    // convention instead of flipping the caller's input.
    CascadeFitResult FocusedShadowCameraSetup::fitSimple(const Vec3& lightDir,
                                                          const Vec3 camFrustumCorners[8],
                                                          int shadowMapResolution,
                                                          float zMultiplier)
    {
        Vec3 f = lightDir.normalized();
        Vec3 upHint = (std::fabs(f.dot(Vec3(0, 1, 0))) > 0.999f) ? Vec3(0, 0, 1) : Vec3(0, 1, 0);
        Vec3 s = f.cross(upHint).normalized();
        Vec3 u = s.cross(f);

        Vec3 center(0, 0, 0);
        for (int i = 0; i < 8; ++i) center += camFrustumCorners[i];
        center *= (1.0f / 8.0f);

        // Eye = 'center' with its s/u components zeroed out, i.e. projected
        // onto the light's own forward axis only. This gives view-space X/Y
        // of any world point p as exactly s.dot(p)/u.dot(p) - anchored to a
        // FIXED frame (no per-frame-moving pivot), which is what the texel
        // snap below needs: it only cancels panning shimmer if the grid it
        // rounds to doesn't itself drift frame to frame (an earlier version
        // measured X/Y relative to 'center' directly, which does drift as
        // the camera pans, and reintroduced the shimmer the snap was meant
        // to remove). View-space Z, in contrast, comes out as -f.dot(p) +
        // f.dot(center) = -f.dot(p-center) - i.e. relative to 'center', not
        // to world origin - deliberately, so the ortho near/far pair stays a
        // small span near zero instead of sitting at this scene's actual
        // absolute light-space depth (camera far clip here is 100000; an
        // ortho matrix built from near/far a few tens of thousands of units
        // from zero loses enough float32 precision in Mat4::Ortho's
        // (far+near)/(far-near) terms to visibly break the depth compare -
        // shadows faded/vanished at range, which is what pinning eye at the
        // true world origin caused).
        Vec3 eye = f * f.dot(center);
        Mat4 lightView = Mat4::LookAt(eye, eye + f, upHint);

        Vec3 lsMin(1e30f, 1e30f, 1e30f), lsMax(-1e30f, -1e30f, -1e30f);
        for (int i = 0; i < 8; ++i)
        {
            Vec4 trf = lightView * Vec4(camFrustumCorners[i].x, camFrustumCorners[i].y, camFrustumCorners[i].z, 1.0f);
            lsMin = lsMin.Min(Vec3(trf.x, trf.y, trf.z));
            lsMax = lsMax.Max(Vec3(trf.x, trf.y, trf.z));
        }

        // Texel-snap the window's X/Y bounds to kill sub-pixel shimmer as the
        // view camera moves - the LearnOpenGL tutorial this is ported from
        // doesn't do this (a known limitation of that base version); shifting
        // both min and max by the same delta snaps the window without
        // changing its size. Needed regardless of which algorithm computes
        // the bounds whenever they're re-fit fresh every frame like this one.
        if (shadowMapResolution > 0)
        {
            float worldTexelSizeX = (lsMax.x - lsMin.x) / static_cast<float>(shadowMapResolution);
            float worldTexelSizeY = (lsMax.y - lsMin.y) / static_cast<float>(shadowMapResolution);
            if (worldTexelSizeX > 1e-8f)
            {
                float snappedMinX = lsMin.x - std::fmod(lsMin.x, worldTexelSizeX);
                lsMax.x += (snappedMinX - lsMin.x);
                lsMin.x = snappedMinX;
            }
            if (worldTexelSizeY > 1e-8f)
            {
                float snappedMinY = lsMin.y - std::fmod(lsMin.y, worldTexelSizeY);
                lsMax.y += (snappedMinY - lsMin.y);
                lsMin.y = snappedMinY;
            }
        }

        // "Tune this parameter according to the scene" - LearnOpenGL's own
        // comment. Expands whichever side of zero each bound is already on,
        // rather than clipping - a crude but simple way to catch casters
        // that stand outside the frustum itself without a real caster-box
        // clip.
        if (lsMin.z < 0.0f) lsMin.z *= zMultiplier; else lsMin.z /= zMultiplier;
        if (lsMax.z < 0.0f) lsMax.z /= zMultiplier; else lsMax.z *= zMultiplier;

        CascadeFitResult result;
        result.viewMatrix = lightView;
        result.projMatrix = Mat4::Ortho(lsMin.x, lsMax.x, lsMin.y, lsMax.y, lsMin.z, lsMax.z);
        result.viewProjMatrix = result.projMatrix * result.viewMatrix;

        // LearnOpenGL's tutorial shadow pass avoids acne via front-face
        // culling on the caster draw instead of a depth bias (see
        // shadow_caster.frag - no bias math needed there at all). A small
        // fixed bias is kept here anyway since this port's caster pass
        // doesn't flip culling per-cascade; 0 would work too once that's
        // wired up.
        result.constantBias = 0.0015f;
        result.normalOffsetBias = 0.0f;
        result.texelSizeWorldSpace = 0.0f;

        return result;
    }

} // namespace Aurora
