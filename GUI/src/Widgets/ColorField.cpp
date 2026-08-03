#include "Aurora/UI/Widgets/ColorField.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

#include <cmath>

namespace Aurora
{
namespace UI
{

namespace
{
const int kWheelDiameter = 110;
const int kWheelRadius = kWheelDiameter / 2;
const int kBarWidth = 18;
const int kBarGap = 10;
const int kPad = 8;
const int kAngleSteps = 48;
const int kRingSteps = 8;
const int kBarSteps = 24;

Color hsvToRgb(float h, float s, float v, unsigned char a)
{
    h = std::fmod(h, 360.0f);
    if (h < 0.0f) h += 360.0f;
    float c = v * s;
    float x = c * (1.0f - std::fabs(std::fmod(h / 60.0f, 2.0f) - 1.0f));
    float m = v - c;
    float r = 0, g = 0, b = 0;
    if (h < 60.0f) { r = c; g = x; b = 0; }
    else if (h < 120.0f) { r = x; g = c; b = 0; }
    else if (h < 180.0f) { r = 0; g = c; b = x; }
    else if (h < 240.0f) { r = 0; g = x; b = c; }
    else if (h < 300.0f) { r = x; g = 0; b = c; }
    else { r = c; g = 0; b = x; }
    return Color(static_cast<unsigned char>((r + m) * 255.0f),
                static_cast<unsigned char>((g + m) * 255.0f),
                static_cast<unsigned char>((b + m) * 255.0f), a);
}

void rgbToHsv(const Color& col, float& h, float& s, float& v)
{
    float r = col.r / 255.0f, g = col.g / 255.0f, b = col.b / 255.0f;
    float mx = Max(Max(r, g), b), mn = Min(Min(r, g), b);
    v = mx;
    float d = mx - mn;
    s = (mx <= 0.0f) ? 0.0f : d / mx;
    if (d <= 0.00001f)
        h = 0.0f;
    else if (mx == r)
        h = 60.0f * std::fmod(((g - b) / d), 6.0f);
    else if (mx == g)
        h = 60.0f * (((b - r) / d) + 2.0f);
    else
        h = 60.0f * (((r - g) / d) + 4.0f);
    if (h < 0.0f) h += 360.0f;
}

int popupWidth(bool useAlpha)
{
    int w = kPad * 2 + kWheelDiameter + kBarGap + kBarWidth;
    if (useAlpha)
        w += kBarGap + kBarWidth;
    return w;
}

} // namespace

// ---------------------------------------------------------------------
// ColorWheelPopup - hue/saturation wheel + value bar (+ alpha bar). This
// is a private implementation detail of ColorField, not a reusable
// standalone widget, so it lives entirely in this .cpp.
// ---------------------------------------------------------------------
class ColorWheelPopup : public Element
{
public:
    ColorWheelPopup(Environment* env, Element* parent, bool useAlpha)
        : Element(env, parent, -1,
                  IntRect(0, parent->getRelativeRect().height, popupWidth(useAlpha), kPad * 2 + kWheelDiameter))
        , mOwner(nullptr)
        , mUseAlpha(useAlpha)
        , mHue(0.0f)
        , mSat(0.0f)
        , mVal(1.0f)
        , mAlpha(1.0f)
        , mDragTarget(DragNone)
    {
        setNotClipped(true);
    }

    void setOwner(ColorField* owner) { mOwner = owner; }

    void setFromColor(const Color& c)
    {
        rgbToHsv(c, mHue, mSat, mVal);
        mAlpha = c.a / 255.0f;
    }

    Color toColor() const
    {
        Color c = hsvToRgb(mHue, mSat, mVal, 255);
        c.a = mUseAlpha ? static_cast<unsigned char>(mAlpha * 255.0f) : 255;
        return c;
    }

    virtual void draw() override;
    virtual bool onEvent(const Event& event) override;

private:
    enum DragTarget { DragNone, DragWheel, DragValue, DragAlpha };

    int wheelCenterX() const { return rectLeft(mAbsoluteRect) + kPad + kWheelRadius; }
    int wheelCenterY() const { return rectTop(mAbsoluteRect) + kPad + kWheelRadius; }

    IntRect valueBarRect() const
    {
        int x = rectLeft(mAbsoluteRect) + kPad + kWheelDiameter + kBarGap;
        return IntRect(x, rectTop(mAbsoluteRect) + kPad, kBarWidth, kWheelDiameter);
    }

    IntRect alphaBarRect() const
    {
        IntRect vb = valueBarRect();
        return IntRect(rectRight(vb) + kBarGap, vb.y, kBarWidth, vb.height);
    }

    void updateFromWheel(int x, int y)
    {
        float dx = static_cast<float>(x - wheelCenterX());
        float dy = static_cast<float>(y - wheelCenterY());
        float dist = std::sqrt(dx * dx + dy * dy);
        mSat = Clamp(dist / static_cast<float>(kWheelRadius), 0.0f, 1.0f);
        float angle = std::atan2(dy, dx) * 180.0f / 3.14159265f;
        if (angle < 0.0f) angle += 360.0f;
        mHue = angle;
        notifyOwner();
    }

    void updateFromValueBar(int y)
    {
        IntRect r = valueBarRect();
        float t = Clamp(static_cast<float>(y - r.y) / static_cast<float>(r.height), 0.0f, 1.0f);
        mVal = 1.0f - t; // top = full value/brightness
        notifyOwner();
    }

    void updateFromAlphaBar(int y)
    {
        IntRect r = alphaBarRect();
        float t = Clamp(static_cast<float>(y - r.y) / static_cast<float>(r.height), 0.0f, 1.0f);
        mAlpha = 1.0f - t; // top = fully opaque
        notifyOwner();
    }

    void notifyOwner();

    ColorField* mOwner;
    bool mUseAlpha;
    float mHue, mSat, mVal, mAlpha;
    DragTarget mDragTarget;
};

void ColorWheelPopup::notifyOwner()
{
    if (mOwner)
        mOwner->onPopupColorChanged(toColor());
}

bool ColorWheelPopup::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MousePressed:
        {
            int dx = event.mouseX - wheelCenterX();
            int dy = event.mouseY - wheelCenterY();
            if (dx * dx + dy * dy <= kWheelRadius * kWheelRadius)
            {
                mDragTarget = DragWheel;
                updateFromWheel(event.mouseX, event.mouseY);
            }
            else if (UI::isPointInside(valueBarRect(), event.mouseX, event.mouseY))
            {
                mDragTarget = DragValue;
                updateFromValueBar(event.mouseY);
            }
            else if (mUseAlpha && UI::isPointInside(alphaBarRect(), event.mouseX, event.mouseY))
            {
                mDragTarget = DragAlpha;
                updateFromAlphaBar(event.mouseY);
            }
            return true;
        }

        case EventType::MouseMoved:
            switch (mDragTarget)
            {
                case DragWheel: updateFromWheel(event.mouseX, event.mouseY); break;
                case DragValue: updateFromValueBar(event.mouseY); break;
                case DragAlpha: updateFromAlphaBar(event.mouseY); break;
                default: break;
            }
            return true;

        case EventType::MouseReleased:
            mDragTarget = DragNone;
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void ColorWheelPopup::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawButtonPaneStandard(mAbsoluteRect, &mAbsoluteClippingRect);

    // Hue/saturation wheel: angle = hue, radius = saturation, flat-shaded
    // per angular*radial cell (no per-vertex gradient support in
    // BatchRenderer) - kAngleSteps/kRingSteps chosen high enough that it
    // reads as smooth at this size.
    float cx = static_cast<float>(wheelCenterX());
    float cy = static_cast<float>(wheelCenterY());
    for (int ring = 0; ring < kRingSteps; ++ring)
    {
        float r0 = kWheelRadius * static_cast<float>(ring) / kRingSteps;
        float r1 = kWheelRadius * static_cast<float>(ring + 1) / kRingSteps;
        float sat = static_cast<float>(ring + 1) / kRingSteps;

        for (int a = 0; a < kAngleSteps; ++a)
        {
            float a0 = 360.0f * static_cast<float>(a) / kAngleSteps;
            float a1 = 360.0f * static_cast<float>(a + 1) / kAngleSteps;
            float hue = (a0 + a1) * 0.5f;

            Color cellColor = hsvToRgb(hue, sat, mVal, 255);
            batch->SetColor(cellColor.r, cellColor.g, cellColor.b, cellColor.a);

            float ca0 = a0 * 3.14159265f / 180.0f, sa0 = std::sin(ca0), co0 = std::cos(ca0);
            float ca1 = a1 * 3.14159265f / 180.0f, sa1 = std::sin(ca1), co1 = std::cos(ca1);

            float x00 = cx + r0 * co0, y00 = cy + r0 * sa0;
            float x01 = cx + r0 * co1, y01 = cy + r0 * sa1;
            float x10 = cx + r1 * co0, y10 = cy + r1 * sa0;
            float x11 = cx + r1 * co1, y11 = cy + r1 * sa1;

            batch->DrawTriangle(x00, y00, x01, y01, x11, y11);
            batch->DrawTriangle(x00, y00, x11, y11, x10, y10);
        }
    }

    // Marker at the current hue/sat.
    {
        float ang = mHue * 3.14159265f / 180.0f;
        float mx = cx + mSat * kWheelRadius * std::cos(ang);
        float my = cy + mSat * kWheelRadius * std::sin(ang);
        batch->SetColor(static_cast<unsigned char>(0), 0, 0, 255);
        batch->DrawRing(mx, my, 4.0f, 6.0f, true, 12);
        batch->SetColor(static_cast<unsigned char>(255), 255, 255, 255);
        batch->DrawRing(mx, my, 2.0f, 4.0f, true, 12);
    }

    // Value bar: vertical brightness gradient at the current hue/sat.
    IntRect vRect = valueBarRect();
    for (int i = 0; i < kBarSteps; ++i)
    {
        float t = static_cast<float>(i) / kBarSteps;
        float val = 1.0f - t;
        Color stepColor = hsvToRgb(mHue, mSat, val, 255);
        IntRect stepRect(vRect.x, vRect.y + i * vRect.height / kBarSteps, vRect.width,
                         vRect.height / kBarSteps + 1);
        skin->draw2DRectangle(stepColor, stepRect, &mAbsoluteClippingRect);
    }
    {
        int markerY = vRect.y + static_cast<int>((1.0f - mVal) * vRect.height);
        skin->draw2DRectangle(Color(255, 255, 255, 255), IntRect(vRect.x - 2, markerY - 1, vRect.width + 4, 2), &mAbsoluteClippingRect);
    }

    // Alpha bar: current color faded against the panel's own background,
    // approximating transparency without a checkerboard/real blending.
    if (mUseAlpha)
    {
        IntRect aRect = alphaBarRect();
        Color rgb = hsvToRgb(mHue, mSat, mVal, 255);
        Color backdrop = skin->getColor(DefaultColor::Face);
        for (int i = 0; i < kBarSteps; ++i)
        {
            float t = static_cast<float>(i) / kBarSteps;
            float alpha = 1.0f - t;
            Color stepColor(
                static_cast<unsigned char>(backdrop.r + (rgb.r - backdrop.r) * alpha),
                static_cast<unsigned char>(backdrop.g + (rgb.g - backdrop.g) * alpha),
                static_cast<unsigned char>(backdrop.b + (rgb.b - backdrop.b) * alpha), 255);
            IntRect stepRect(aRect.x, aRect.y + i * aRect.height / kBarSteps, aRect.width,
                             aRect.height / kBarSteps + 1);
            skin->draw2DRectangle(stepColor, stepRect, &mAbsoluteClippingRect);
        }
        int markerY = aRect.y + static_cast<int>((1.0f - mAlpha) * aRect.height);
        skin->draw2DRectangle(Color(255, 255, 255, 255), IntRect(aRect.x - 2, markerY - 1, aRect.width + 4, 2), &mAbsoluteClippingRect);
    }

    Element::draw();
}

// ---------------------------------------------------------------------
// ColorField
// ---------------------------------------------------------------------

ColorField::ColorField(Environment* env, Element* parent, int id, const IntRect& rect, bool useAlpha)
    : Element(env, parent, id, rect)
    , mColor(255, 255, 255, 255)
    , mUseAlpha(useAlpha)
    , mHovered(false)
    , mPopup(nullptr)
    , mOpening(false)
{
    setType(ElementType::ColorField);
}

ColorField::~ColorField()
{
    // mPopup, if open, is a normal child Element - ~Element() (base dtor)
    // deletes it; nothing extra to do here.
}

void ColorField::setColor(const Color& c)
{
    mColor = c;
    if (!mUseAlpha)
        mColor.a = 255;
}

void ColorField::openPopup()
{
    if (mPopup)
        return;

    mPopup = new ColorWheelPopup(mEnvironment, this, mUseAlpha);
    mPopup->setOwner(this);
    mPopup->setFromColor(mColor);

    // Flip above if there isn't room below (same check ComboBox's dropdown
    // uses), and nudge left if it would run off the right edge of the
    // screen (same idea as ContextMenu's submenu flip) - a swatch near the
    // bottom or right edge of its window shouldn't produce a popup that's
    // partly cut off or drawn off-screen.
    IntRect popupRect = mPopup->getRelativeRect();
    Element* root = mEnvironment->getRoot();
    int screenW = root ? root->getAbsoluteRect().width : popupRect.width;
    int screenH = root ? root->getAbsoluteRect().height : 0;
    int absTop = rectTop(mAbsoluteRect);
    int absBottom = rectBottom(mAbsoluteRect);
    int absLeft = rectLeft(mAbsoluteRect);

    bool openAbove = (absBottom + popupRect.height > screenH) && (absTop - popupRect.height >= 0);
    int relY = openAbove ? -popupRect.height : mRelativeRect.height;

    int relX = 0;
    if (absLeft + popupRect.width > screenW)
        relX = -((absLeft + popupRect.width) - screenW);

    mPopup->setRelativeRect(IntRect(relX, relY, popupRect.width, popupRect.height));

    mOpening = true;
    mEnvironment->setFocus(mPopup);
    mOpening = false;
}

void ColorField::closePopup()
{
    if (!mPopup)
        return;

    ColorWheelPopup* toDelete = mPopup;
    mPopup = nullptr; // clear first: any reentrant FocusLost this triggers must see "already closed"

    mEnvironment->removeFocus(toDelete);
    removeChild(toDelete);
    delete toDelete;

    mEnvironment->setFocus(this);
}

void ColorField::togglePopup()
{
    if (mPopup)
        closePopup();
    else
        openPopup();
}

void ColorField::onPopupColorChanged(const Color& c)
{
    mColor = c;
    if (!mUseAlpha)
        mColor.a = 255;
    notifyChanged();
}

void ColorField::notifyChanged()
{
    Event evt;
    evt.type = EventType::ColorFieldChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

bool ColorField::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::ElementHovered:
            mHovered = true;
            return true;

        case EventType::ElementLeft:
            mHovered = false;
            return true;

        case EventType::MousePressed:
            if (isPointInside(event.mouseX, event.mouseY))
                mEnvironment->setFocus(this);
            return true;

        case EventType::MouseReleased:
            if (isPointInside(event.mouseX, event.mouseY))
                togglePopup();
            return true;

        case EventType::ElementFocusLost:
            if (event.caller == mPopup && !mOpening)
                closePopup();
            return true;

        default:
            break;
    }

    return Element::onEvent(event);
}

void ColorField::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawSunkenPane(mColor, false, true, mAbsoluteRect, &mAbsoluteClippingRect);
    if (mHovered)
    {
        Color hover = skin->getColor(DefaultColor::ActiveBorder);
        hover.setAlpha(90);
        skin->draw2DRectangle(hover, mAbsoluteRect, &mAbsoluteClippingRect);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
