/** ****************************************************************************
  Aurora-style Light. Pure data - no GL, no scene graph dependency. A
  SceneNode will eventually own/position these; for now RenderSystem holds a
  flat list fed straight into the shader auto-constants (ACT_LIGHT_*).
**************************************************************************** */
#ifndef __Aurora_Light_H__
#define __Aurora_Light_H__

#include "Aurora/Math.h"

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
        , mVisible(true)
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

    void setVisible(bool visible) { mVisible = visible; }
    bool isVisible() const { return mVisible; }

private:
    LightType mType;
    Vec3 mPosition;
    Vec3 mDirection;
    Vec3 mDiffuse;
    Vec3 mSpecular;
    float mRange;
    float mAttenConstant, mAttenLinear, mAttenQuadratic;
    float mSpotInnerDeg, mSpotOuterDeg;
    bool mVisible;
};

} // namespace Aurora

#endif
