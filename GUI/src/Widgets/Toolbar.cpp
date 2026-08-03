#include "Aurora/UI/Widgets/Toolbar.h"
#include "Aurora/UI/Widgets/Button.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

Toolbar::Toolbar(Environment* env, Element* parent, int id)
    : Element(env, parent, id, IntRect(0, 0, 100, 30))
    , mButtonX(5)
{
    setType(ElementType::Toolbar);
    Skin* skin = mEnvironment->getSkin();
    int height = skin ? skin->getSize(DefaultSize::MenuHeight) : 30;

    int parentWidth = 100;
    int y = 0;
    if (mParent)
    {
        parentWidth = mParent->getAbsoluteRect().width;

        // Stack below any other Toolbar, and below the menu bar, already
        // docked to this parent - the menu bar sits above the toolbar row.
        for (Element* sibling : mParent->getChildren())
        {
            if (sibling == this)
                continue;
            if (sibling->getType() == ElementType::Toolbar || sibling->getType() == ElementType::Menu)
                y = Max(y, rectBottom(sibling->getRelativeRect()));
        }
    }

    setRelativeRect(IntRect(0, y, parentWidth, height));
}

Button* Toolbar::addButton(int id, const std::string& text, bool pushButton)
{
    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();

    int height = mRelativeRect.height - 4;
    int width = height; // square minimum, big enough for an icon button

    if (!text.empty() && skin && batch)
    {
        int textW = skin->getFont()->getTextWidth(batch, text, kDefaultFontSize);
        width = Max(width, textW + 12);
    }

    IntRect rect(mButtonX, 2, width, height);
    mButtonX += width + 3;

    Button* button = mEnvironment->addButton(rect, this, id, text);
    if (button)
    {
        button->setSubElement(true);
        button->setPushButton(pushButton);
    }
    return button;
}

void Toolbar::addSeparator()
{
    mButtonX += 4;
    mSeparatorX.push_back(mButtonX);
    mButtonX += 5;
}

bool Toolbar::onEvent(const Event& event)
{
   
    if (event.type == EventType::MousePressed && isPointInside(event.mouseX, event.mouseY))
        return true;

    return Element::onEvent(event);
}

void Toolbar::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->draw2DRectangle(skin->getColor(DefaultColor::Face), mAbsoluteRect, &mAbsoluteClippingRect);

    IntRect bottomLine = mAbsoluteRect;
    bottomLine.y = rectBottom(mAbsoluteRect) - 1;
    bottomLine.height = 1;
    skin->draw2DRectangle(skin->getColor(DefaultColor::Shadow), bottomLine, &mAbsoluteClippingRect);

    for (int sepX : mSeparatorX)
    {
        IntRect line(rectLeft(mAbsoluteRect) + sepX, rectTop(mAbsoluteRect) + 3, 1, mAbsoluteRect.height - 6);
        skin->draw2DRectangle(skin->getColor(DefaultColor::Shadow), line, &mAbsoluteClippingRect);

        IntRect highlight(line.x + 1, line.y, 1, line.height);
        skin->draw2DRectangle(skin->getColor(DefaultColor::HighLight), highlight, &mAbsoluteClippingRect);
    }

    Element::draw();
}

} // namespace UI
} // namespace Aurora
