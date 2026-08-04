#include "Aurora/UI/Widgets/PropertyGrid.h"
#include "Aurora/UI/Widgets/ScrollBar.h"
#include "Aurora/UI/Widgets/Switch.h"
#include "Aurora/UI/Widgets/DragFloat.h"
#include "Aurora/UI/Widgets/EditBox.h"
#include "Aurora/UI/Widgets/ComboBox.h"
#include "Aurora/UI/Widgets/VectorField.h"
#include "Aurora/UI/Widgets/ColorField.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

namespace
{
const int kFontSize = 16;
const int kRowPadding = 3;
const int kColumnGap = 4;
}

PropertyGrid::PropertyGrid(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mRowHeight(26)
    , mLabelWidth(110)
    , mScrollBar(nullptr)
    , mLastChanged(-1)
{
    setType(ElementType::PropertyGrid);

    Skin* skin = mEnvironment->getSkin();
    Font* font = skin ? skin->getFont() : nullptr;
    mRowHeight = font ? font->getLineHeight(kFontSize) + 2 * kRowPadding + 4 : 26;

    int sbSize = skin ? skin->getSize(DefaultSize::ScrollBarSize) : 14;
    IntRect sbRect(mRelativeRect.width - sbSize, 0, sbSize, mRelativeRect.height);
    mScrollBar = mEnvironment->addScrollBar(sbRect, false, this);
    if (mScrollBar)
        mScrollBar->setSubElement(true);
}

int PropertyGrid::addRow(const std::string& name, PropertyType type, void* userData)
{
    Row row;
    row.name = name;
    row.type = type;
    row.userData = userData;
    mRows.push_back(row);
    return static_cast<int>(mRows.size()) - 1;
}

int PropertyGrid::addBool(const std::string& name, bool value, void* userData)
{
    int handle = addRow(name, PropertyType::Bool, userData);
    Switch* sw = mEnvironment->addSwitch(IntRect(0, 0, 40, 20), this);
    if (sw)
    {
        sw->setChecked(value);
        mRows[handle].editor = sw;
    }
    mLastChanged = -1; // setChecked() above fires SwitchChanged if value != the default false - that's initial setup, not a user edit
    relayout();
    return handle;
}

int PropertyGrid::addFloat(const std::string& name, float value, void* userData)
{
    int handle = addRow(name, PropertyType::Float, userData);
    DragFloat* df = mEnvironment->addDragFloat(IntRect(0, 0, 80, 20), this);
    if (df)
    {
        df->setValue(value);
        mRows[handle].editor = df;
    }
    mLastChanged = -1; // initial setValue() above, not a user edit
    relayout();
    return handle;
}

int PropertyGrid::addFloatRange(const std::string& name, float value, float min, float max, void* userData)
{
    int handle = addRow(name, PropertyType::Float, userData);
    DragFloat* df = mEnvironment->addDragFloat(IntRect(0, 0, 80, 20), this);
    if (df)
    {
        df->setRange(min, max);
        df->setValue(value);
        mRows[handle].editor = df;
    }
    mLastChanged = -1; // initial setValue() above, not a user edit
    relayout();
    return handle;
}

int PropertyGrid::addInt(const std::string& name, int value, void* userData)
{
    int handle = addRow(name, PropertyType::Int, userData);
    DragFloat* df = mEnvironment->addDragFloat(IntRect(0, 0, 80, 20), this);
    if (df)
    {
        df->setDecimals(0);
        df->setSpeed(1.0f);
        df->setValue(static_cast<float>(value));
        mRows[handle].editor = df;
    }
    mLastChanged = -1; // initial setValue() above, not a user edit
    relayout();
    return handle;
}

int PropertyGrid::addString(const std::string& name, const std::string& value, void* userData)
{
    int handle = addRow(name, PropertyType::String, userData);
    EditBox* eb = mEnvironment->addEditBox(IntRect(0, 0, 80, 20), this, -1, value);
    if (eb)
        mRows[handle].editor = eb;
    relayout();
    return handle;
}

int PropertyGrid::addEnum(const std::string& name, const std::vector<std::string>& options,
                          int selected, void* userData)
{
    int handle = addRow(name, PropertyType::Enum, userData);
    ComboBox* cb = mEnvironment->addComboBox(IntRect(0, 0, 80, 20), this);
    if (cb)
    {
        for (const std::string& option : options)
            cb->addItem(option);
        if (selected >= 0 && selected < static_cast<int>(options.size()))
            cb->setSelected(selected);
        mRows[handle].editor = cb;
    }
    relayout();
    return handle;
}

int PropertyGrid::addVectorRow(const std::string& name, PropertyType type, int componentCount, void* userData)
{
    int handle = addRow(name, type, userData);
    VectorField* field = mEnvironment->addVectorField(IntRect(0, 0, 100, 20), componentCount, this);
    mRows[handle].editor = field;
    relayout();
    return handle;
}

int PropertyGrid::addVec2(const std::string& name, const Vec2& value, void* userData)
{
    int handle = addVectorRow(name, PropertyType::Vec2, 2, userData);
    if (VectorField* field = static_cast<VectorField*>(mRows[handle].editor))
        field->setVec2(value);
    mLastChanged = -1; // initial setVec2() above (via each DragFloat's setValue) is not a user edit
    return handle;
}

int PropertyGrid::addVec3(const std::string& name, const Vec3& value, void* userData)
{
    int handle = addVectorRow(name, PropertyType::Vec3, 3, userData);
    if (VectorField* field = static_cast<VectorField*>(mRows[handle].editor))
        field->setVec3(value);
    mLastChanged = -1;
    return handle;
}

int PropertyGrid::addVec4(const std::string& name, const Vec4& value, void* userData)
{
    int handle = addVectorRow(name, PropertyType::Vec4, 4, userData);
    if (VectorField* field = static_cast<VectorField*>(mRows[handle].editor))
        field->setVec4(value);
    mLastChanged = -1;
    return handle;
}

int PropertyGrid::addColor(const std::string& name, const Color& value, bool useAlpha, void* userData)
{
    int handle = addRow(name, PropertyType::Color, userData);
    ColorField* field = mEnvironment->addColorField(IntRect(0, 0, 140, 20), useAlpha, this);
    if (field)
    {
        field->setColor(value);
        mRows[handle].editor = field;
    }
    mLastChanged = -1; // initial setColor() above is not a user edit
    relayout();
    return handle;
}

void PropertyGrid::removeProperty(int handle)
{
    if (!isValidProperty(handle))
        return;
    if (mRows[handle].editor)
    {
        removeChild(mRows[handle].editor);
        delete mRows[handle].editor;
        mRows[handle].editor = nullptr;
    }
    mRows[handle].alive = false;
    relayout();
}

void PropertyGrid::clear()
{
    for (Row& row : mRows)
    {
        if (row.editor)
        {
            removeChild(row.editor);
            delete row.editor;
        }
    }
    mRows.clear();
    mLastChanged = -1;
    relayout();
}

bool PropertyGrid::isValidProperty(int handle) const
{
    return handle >= 0 && handle < static_cast<int>(mRows.size()) && mRows[handle].alive;
}

PropertyGrid::PropertyType PropertyGrid::getPropertyType(int handle) const
{
    // Keep this query as safe as the other handle-based getters. There is
    // no Invalid enum value for compatibility, so Bool is the neutral
    // fallback; callers can use isValidProperty() to distinguish it.
    return isValidProperty(handle) ? mRows[handle].type : PropertyType::Bool;
}

const std::string& PropertyGrid::getPropertyName(int handle) const
{
    static const std::string empty;
    return isValidProperty(handle) ? mRows[handle].name : empty;
}

bool PropertyGrid::getBool(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Bool)
        return false;
    return static_cast<Switch*>(mRows[handle].editor)->isChecked();
}

float PropertyGrid::getFloat(int handle) const
{
    if (!isValidProperty(handle))
        return 0.0f;
    if (mRows[handle].type != PropertyType::Float && mRows[handle].type != PropertyType::Int)
        return 0.0f;
    return static_cast<DragFloat*>(mRows[handle].editor)->getValue();
}

int PropertyGrid::getInt(int handle) const
{
    return static_cast<int>(getFloat(handle));
}

std::string PropertyGrid::getString(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::String)
        return std::string();
    return mRows[handle].editor->getText();
}

int PropertyGrid::getEnumSelected(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Enum)
        return -1;
    return static_cast<ComboBox*>(mRows[handle].editor)->getSelected();
}

Vec2 PropertyGrid::getVec2(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Vec2)
        return Vec2(0.0f, 0.0f);
    return static_cast<VectorField*>(mRows[handle].editor)->getVec2();
}

Vec3 PropertyGrid::getVec3(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Vec3)
        return Vec3(0.0f, 0.0f, 0.0f);
    return static_cast<VectorField*>(mRows[handle].editor)->getVec3();
}

Vec4 PropertyGrid::getVec4(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Vec4)
        return Vec4(0.0f, 0.0f, 0.0f, 0.0f);
    return static_cast<VectorField*>(mRows[handle].editor)->getVec4();
}

Color PropertyGrid::getColor(int handle) const
{
    if (!isValidProperty(handle) || mRows[handle].type != PropertyType::Color)
        return Color();
    return static_cast<ColorField*>(mRows[handle].editor)->getColor();
}

void PropertyGrid::setUserData(int handle, void* userData)
{
    if (isValidProperty(handle))
        mRows[handle].userData = userData;
}

void* PropertyGrid::getUserData(int handle) const
{
    return isValidProperty(handle) ? mRows[handle].userData : nullptr;
}

void PropertyGrid::relayout()
{
    int valueX = mLabelWidth + kColumnGap;
    int valueWidth = mRelativeRect.width - valueX;
    if (mScrollBar && mScrollBar->isVisible())
        valueWidth -= mScrollBar->getAbsoluteRect().width;
    if (valueWidth < 0) valueWidth = 0;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;

    int rowIndex = 0;
    for (Row& row : mRows)
    {
        if (!row.alive)
            continue;

        int rowTopPx = rowIndex * mRowHeight - sbPos;

        if (row.editor)
        {
            int editorY = rowTopPx + kRowPadding;
            int editorHeight = mRowHeight - 2 * kRowPadding;

            // A Switch is a fixed-size toggle, not a text field - stretching
            // it to the full value column renders as a stretched-out pill.
            // Keep it compact and left-aligned instead. Vectors (VectorField
            // now properly re-lays-out its X/Y/Z/W DragFloats on resize, see
            // VectorField::setRelativeRect) stay on the row's single line
            // like everything else, just using the full value column width.
            int editorWidth = (row.type == PropertyType::Bool) ? Min(46, valueWidth) : valueWidth;
            row.editor->setRelativeRect(IntRect(valueX, editorY, editorWidth, editorHeight));
        }

        ++rowIndex;
    }

    int totalHeight = rowIndex * mRowHeight;
    if (mScrollBar)
    {
        mScrollBar->setMax(Max(0, totalHeight - mRelativeRect.height));
        mScrollBar->setSmallStep(mRowHeight);
        mScrollBar->setLargeStep(2 * mRowHeight);
        mScrollBar->setVisible(totalHeight > mRelativeRect.height);
    }
}

int PropertyGrid::findRowByEditor(Element* editor) const
{
    for (size_t i = 0; i < mRows.size(); ++i)
    {
        if (mRows[i].alive && mRows[i].editor == editor)
            return static_cast<int>(i);
    }
    return -1;
}

void PropertyGrid::notifyChanged(int handle)
{
    mLastChanged = handle;

    Event evt;
    evt.type = EventType::PropertyChanged;
    evt.caller = this;
    if (mParent)
        mParent->onEvent(evt);
}

bool PropertyGrid::onEvent(const Event& event)
{
    switch (event.type)
    {
        case EventType::MouseWheel:
            if (mScrollBar)
            {
                mScrollBar->setPos(mScrollBar->getPos() + (event.mouseWheel > 0 ? -1 : 1) * (-mRowHeight / 2));
                relayout();
            }
            return true;

        case EventType::ScrollBarChanged:
            if (event.caller == mScrollBar)
            {
                relayout();
                return true;
            }
            break;

        case EventType::SwitchChanged:
        case EventType::DragFloatChanged:
        case EventType::ComboBoxChanged:
        case EventType::EditBoxEnter:
        case EventType::VectorFieldChanged:
        case EventType::ColorFieldChanged:
        {
            int row = findRowByEditor(event.caller);
            if (row != -1)
            {
                notifyChanged(row);
                return true;
            }
            break;
        }

        default:
            break;
    }

    return Element::onEvent(event);
}

void PropertyGrid::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->drawSunkenPane(skin->getColor(DefaultColor::Face), false, true, mAbsoluteRect, &mAbsoluteClippingRect);

    IntRect clip = mAbsoluteClippingRect;
    clip.x += 1;
    clip.y += 1;
    clip.width -= 2;
    clip.height -= 2;
    if (mScrollBar && mScrollBar->isVisible())
        clip.width -= mScrollBar->getAbsoluteRect().width;

    int sbPos = mScrollBar ? mScrollBar->getPos() : 0;
    Font* font = skin->getFont();
    Color textColor = skin->getColor(DefaultColor::ButtonText);

    int rowIndex = 0;
    bool stripe = false;
    for (const Row& row : mRows)
    {
        if (!row.alive)
            continue;

        int rowTop = rectTop(mAbsoluteRect) + rowIndex * mRowHeight - sbPos;

        if (rowTop + mRowHeight >= clip.y && rowTop <= rectBottom(clip))
        {
            if (stripe)
            {
                IntRect stripeRect(clip.x, rowTop, clip.width, mRowHeight);
                Color stripeColor = skin->getColor(DefaultColor::Window);
                stripeColor.setAlpha(60);
                skin->draw2DRectangle(stripeColor, stripeRect, &clip);
            }

            int textY = rowTop + (mRowHeight - font->getLineHeight(kFontSize)) / 2;
            font->drawText(batch, row.name, rectLeft(mAbsoluteRect) + 6, textY, kFontSize, textColor);
        }

        stripe = !stripe;
        ++rowIndex;
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
