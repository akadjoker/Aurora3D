#include "Aurora/UI/Widgets/VectorField.h"
#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const int kLabelWidth = 14;
const int kGap = 4;
const char* kAxisNames[4] = {"X", "Y", "Z", "W"};
// Same red/green/blue/white axis-color convention Unity's Vector fields use.
const Color kAxisColors[4] = {
    Color(200, 70, 70, 255),
    Color(90, 170, 90, 255),
    Color(70, 120, 200, 255),
    Color(180, 180, 180, 255),
};
}

VectorField::VectorField(Environment* env, Element* parent, int id, const IntRect& rect, int componentCount)
    : Element(env, parent, id, rect)
    , mComponentCount(Clamp(componentCount, 2, 4))
{
    setType(ElementType::VectorField);

    for (int i = 0; i < 4; ++i)
        mFields[i] = nullptr;
    for (int i = 0; i < mComponentCount; ++i)
        mFields[i] = mEnvironment->addDragFloat(IntRect(0, 0, 1, 1), this);

    layoutFields();
}

void VectorField::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    layoutFields();
}

void VectorField::layoutFields()
{
    if (mComponentCount <= 0)
        return;

    int fieldWidth = (mRelativeRect.width - (mComponentCount - 1) * kGap) / mComponentCount;
    for (int i = 0; i < mComponentCount; ++i)
    {
        if (!mFields[i])
            continue;
        int x = i * (fieldWidth + kGap);
        int w = Max(fieldWidth - kLabelWidth, 0);
        mFields[i]->setRelativeRect(IntRect(x + kLabelWidth, 0, w, mRelativeRect.height));
    }
}

void VectorField::setComponent(int index, float value)
{
    if (index >= 0 && index < mComponentCount && mFields[index])
        mFields[index]->setValue(value);
}

float VectorField::getComponent(int index) const
{
    return (index >= 0 && index < mComponentCount && mFields[index]) ? mFields[index]->getValue() : 0.0f;
}

void VectorField::setVec2(const Vec2& v) { setComponent(0, v.x); setComponent(1, v.y); }
Vec2 VectorField::getVec2() const { return Vec2(getComponent(0), getComponent(1)); }

void VectorField::setVec3(const Vec3& v) { setComponent(0, v.x); setComponent(1, v.y); setComponent(2, v.z); }
Vec3 VectorField::getVec3() const { return Vec3(getComponent(0), getComponent(1), getComponent(2)); }

void VectorField::setVec4(const Vec4& v) { setComponent(0, v.x); setComponent(1, v.y); setComponent(2, v.z); setComponent(3, v.w); }
Vec4 VectorField::getVec4() const { return Vec4(getComponent(0), getComponent(1), getComponent(2), getComponent(3)); }

int VectorField::findComponentIndex(Element* editor) const
{
    for (int i = 0; i < mComponentCount; ++i)
    {
        if (mFields[i] == editor)
            return i;
    }
    return -1;
}

void VectorField::notifyChanged()
{
    Event evt;
    evt.type = EventType::VectorFieldChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

bool VectorField::onEvent(const Event& event)
{
    if (event.type == EventType::DragFloatChanged && findComponentIndex(event.caller) != -1)
    {
        notifyChanged();
        return true;
    }
    return Element::onEvent(event);
}

void VectorField::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    Font* font = skin->getFont();
    const int fontSize = 14;

    int fieldWidth = (mRelativeRect.width - (mComponentCount - 1) * kGap) / mComponentCount;
    for (int i = 0; i < mComponentCount; ++i)
    {
        int x = rectLeft(mAbsoluteRect) + i * (fieldWidth + kGap);
        IntRect labelRect(x, rectTop(mAbsoluteRect), kLabelWidth, mRelativeRect.height);
        skin->draw2DRectangle(kAxisColors[i], labelRect, &mAbsoluteClippingRect);

        if (font)
        {
            int textY = rectTop(labelRect) + (labelRect.height - font->getLineHeight(fontSize)) / 2;
            int textW = font->getTextWidth(batch, kAxisNames[i], fontSize);
            int textX = alignTextX(rectLeft(labelRect), kLabelWidth, textW, TextAlign::Center);
            font->drawText(batch, kAxisNames[i], textX, textY, fontSize, Color(255, 255, 255, 255));
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
