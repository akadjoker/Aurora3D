#include "Aurora/UI/Widgets/Panel.h"
#include "Aurora/UI/Layout.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"

namespace Aurora
{
namespace UI
{

Panel::Panel(Environment* env, Element* parent, int id, const IntRect& rect)
    : Element(env, parent, id, rect)
    , mLayout(nullptr)
    , mDrawBackground(false)
{
    setType(ElementType::Panel);
}

Panel::~Panel()
{
    delete mLayout;
}

void Panel::setLayout(Layout* layout)
{
    delete mLayout;
    mLayout = layout;
    if (mLayout)
        mLayout->apply(this);
}

void Panel::addChild(Element* child)
{
    Element::addChild(child);
    if (mLayout)
        mLayout->apply(this);
}

void Panel::removeChild(Element* child)
{
    Element::removeChild(child);
    if (mLayout)
        mLayout->apply(this);
}

void Panel::setRelativeRect(const IntRect& rect)
{
    Element::setRelativeRect(rect);
    if (mLayout)
        mLayout->apply(this);
}

void Panel::draw()
{
    if (!mVisible)
        return;

    if (mDrawBackground)
    {
        Skin* skin = mEnvironment->getSkin();
        BatchRenderer* batch = mEnvironment->getBatchRenderer();
        if (skin && batch)
        {
            applyClip(batch);
            skin->draw2DRectangle(skin->getColor(DefaultColor::Window), mAbsoluteRect, &mAbsoluteClippingRect);
        }
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
