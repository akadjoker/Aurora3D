#pragma once

#include "Aurora/UI/Element.h"

namespace Aurora
{
namespace UI
{

class DragFloat;

// A row of 2-4 DragFloats with small colored X/Y/Z/W prefix labels (same
// red/green/blue/white axis-color convention Unity uses), as one cohesive
// widget instead of loose DragFloats side by side with no indication of
// which is which. Used standalone or by PropertyGrid::addVec2/3/4.
class VectorField : public Element
{
public:
    // componentCount must be 2, 3, or 4.
    VectorField(Environment* env, Element* parent, int id, const IntRect& rect, int componentCount);

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

    // Re-lays-out the DragFloat children to fit the new size - overridden
    // (not just relying on the constructor's one-time layout) because a
    // container like PropertyGrid resizes this widget after creating it.
    virtual void setRelativeRect(const IntRect& rect) override;

    int getComponentCount() const { return mComponentCount; }

    void setComponent(int index, float value);
    float getComponent(int index) const;

    void setVec2(const Vec2& v);
    Vec2 getVec2() const;
    void setVec3(const Vec3& v);
    Vec3 getVec3() const;
    void setVec4(const Vec4& v);
    Vec4 getVec4() const;

private:
    int findComponentIndex(Element* editor) const;
    void notifyChanged();
    void layoutFields();

    DragFloat* mFields[4];
    int mComponentCount;
};

} // namespace UI
} // namespace Aurora
