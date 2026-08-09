/** ****************************************************************************
  Aurora-style Light. Pure data - no GL, no scene graph dependency. A
  SceneNode will eventually own/position these; for now RenderSystem holds a
  flat list fed straight into the shader auto-constants (ACT_LIGHT_*).
**************************************************************************** */
#ifndef __Aurora_Light_H__
#define __Aurora_Light_H__

#include "Aurora/Math.h"
#include <cstdint>

namespace Aurora
{

enum LightType
{
    LT_POINT = 0,
    LT_DIRECTIONAL,
    LT_SPOT
};

class Light
{
public:
    enum LightFlags : uint32_t
    {
        LF_NONE         = 0,
        LF_VISIBLE      = 1u << 0,
        LF_CAST_SHADOWS = 1u << 1,
    };

    explicit Light(LightType type = LT_POINT)
        : mType(type)
        , mPosition(0.0f, 0.0f, 0.0f)
        , mDirection(0.0f, -1.0f, 0.0f)
        , mDiffuse(1.0f, 1.0f, 1.0f)
        , mSpecular(1.0f, 1.0f, 1.0f)
        , mRange(100.0f)
        , mAttenConstant(1.0f)
        , mAttenLinear(0.0f)
        , mAttenQuadratic(0.0f)
        , mSpotInnerDeg(30.0f)
        , mSpotOuterDeg(40.0f)
        , mFlags(LF_VISIBLE | LF_CAST_SHADOWS)
    {}

    void setType(LightType type) { mType = type; }
    LightType getType() const { return mType; }

    void setPosition(const Vec3& p) { mPosition = p; }
    const Vec3& getPosition() const { return mPosition; }

    // Only meaningful for LT_DIRECTIONAL / LT_SPOT.
    void setDirection(const Vec3& d) { mDirection = d.normalized(); }
    const Vec3& getDirection() const { return mDirection; }

    void setDiffuseColour(float r, float g, float b) { mDiffuse = Vec3(r, g, b); }
    const Vec3& getDiffuseColour() const { return mDiffuse; }

    void setSpecularColour(float r, float g, float b) { mSpecular = Vec3(r, g, b); }
    const Vec3& getSpecularColour() const { return mSpecular; }

    // Mirrors Ogre::Light::setAttenuation - range plus the 3 falloff terms.
    void setAttenuation(float range, float constant, float linear, float quadratic)
    {
        mRange = range;
        mAttenConstant = constant;
        mAttenLinear = linear;
        mAttenQuadratic = quadratic;
    }
    float getRange() const { return mRange; }
    float getAttenuationConstant() const { return mAttenConstant; }
    float getAttenuationLinear() const { return mAttenLinear; }
    float getAttenuationQuadratic() const { return mAttenQuadratic; }

    void setSpotlightAngles(float innerDeg, float outerDeg) { mSpotInnerDeg = innerDeg; mSpotOuterDeg = outerDeg; }
    float getSpotlightInnerAngle() const { return mSpotInnerDeg; }
    float getSpotlightOuterAngle() const { return mSpotOuterDeg; }

    void setVisible(bool visible) { setFlag(LF_VISIBLE, visible); }
    bool isVisible() const { return getFlag(LF_VISIBLE); }

    // Whether this light renders into a shadow map. Honoured for point and
    // spot lights by SceneShadows, which hands out a limited number of slots
    // per frame (see getShadowSlot); the sun has its own cascade map.
    void setCastShadows(bool cast) { setFlag(LF_CAST_SHADOWS, cast); }
    bool getCastShadows() const { return getFlag(LF_CAST_SHADOWS); }

    // Which shadow slot this light was given THIS FRAME, or -1 for none.
    // Assigned by SceneShadows during the shadow pass and read by the
    // lighting shaders to pick a sampler - transient state, not authored.
    // A light with castShadows set can still end up at -1 simply because the
    // slots were taken; it then lights normally without casting.
    void setShadowSlot(int slot) { mShadowSlot = slot; }
    int getShadowSlot() const { return mShadowSlot; }

    bool getFlag(LightFlags f) const { return (mFlags & f) != 0; }
    void setFlag(LightFlags f, bool value)
    {
        if (value) mFlags |= f;
        else mFlags &= ~f;
    }

private:
    LightType mType;
    Vec3 mPosition;
    Vec3 mDirection;
    Vec3 mDiffuse;
    Vec3 mSpecular;
    float mRange;
    float mAttenConstant, mAttenLinear, mAttenQuadratic;
    float mSpotInnerDeg, mSpotOuterDeg;
    int mShadowSlot = -1;
    uint32_t mFlags;
};

} // namespace Aurora

#endif
