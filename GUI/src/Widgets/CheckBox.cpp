#include "Aurora/UI/Widgets/CheckBox.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
    namespace UI
    {

        CheckBox::CheckBox(Environment *env, Element *parent, int id, const IntRect &rect)
            : Element(env, parent, id, rect), mChecked(false), mDrawBorder(true), mHovered(false)
        {
            setType(ElementType::CheckBox);
        }

        void CheckBox::setChecked(bool checked)
        {
            if (mChecked != checked)
            {
                mChecked = checked;

                Event evt;
                evt.type = EventType::CheckBoxChanged;
                evt.caller = this;
                evt.mouseX = 0;
                evt.mouseY = 0;

                if (mParent)
                    mParent->onEvent(evt);
            }
        }

        bool CheckBox::onEvent(const Event &event)
        {
            switch (event.type)
            {
            case EventType::ElementHovered:
                mHovered = true;
                return true;

            case EventType::ElementLeft:
                mHovered = false;
                return true;

            case EventType::MouseReleased:
                if (isPointInside(event.mouseX, event.mouseY))
                {
                    setChecked(!mChecked);
                }
                return true;

            default:
                break;
            }

            return Element::onEvent(event);
        }

        void CheckBox::draw()
        {
            if (!mVisible)
                return;

            Skin *skin = mEnvironment->getSkin();
            BatchRenderer *batch = mEnvironment->getBatchRenderer();
            if (!skin || !batch)
                return;
            applyClip(batch);

            const int boxSize = skin->getSize(DefaultSize::CheckBoxWidth);
            const int boxX = rectLeft(mAbsoluteRect);
            const int boxY = rectTop(mAbsoluteRect) +
                             (rectHeight(mAbsoluteRect) - boxSize) / 2;
            IntRect boxRect(boxX, boxY, boxSize, boxSize);

            if (mDrawBorder)
            {
                // Sunken pane look for the checkbox square.
                skin->drawSunkenPane(skin->getColor(DefaultColor::Window), false, true, boxRect, &mAbsoluteClippingRect);
            }
            else
            {
                skin->draw2DRectangle(skin->getColor(DefaultColor::Window), boxRect, &mAbsoluteClippingRect);
            }

            if (mChecked)
            {
                // Draw a simple tick using two lines.
                Color tickColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                           : skin->getColor(DefaultColor::GrayText);
                batch->SetColor(tickColor.r, tickColor.g, tickColor.b, tickColor.a);

                const int pad = boxSize / 4;
                int x0 = boxX + pad;
                int y0 = boxY + boxSize / 2;
                int x1 = boxX + boxSize / 3;
                int y1 = boxY + boxSize - pad;
                int x2 = boxX + boxSize - pad;
                int y2 = boxY + pad;

                batch->DrawLine(static_cast<float>(x0), static_cast<float>(y0),
                                static_cast<float>(x1), static_cast<float>(y1));
                batch->DrawLine(static_cast<float>(x1), static_cast<float>(y1),
                                static_cast<float>(x2), static_cast<float>(y2));
            }

            if (mHovered)
            {
                Color hover = skin->getColor(DefaultColor::Highlight);
                hover.setAlpha(40);
                skin->draw2DRectangle(hover, boxRect, &mAbsoluteClippingRect);
            }

            if (!mText.empty())
            {
                Color textColor = mEnabled ? skin->getColor(DefaultColor::ButtonText)
                                           : skin->getColor(DefaultColor::GrayText);

                Font *font = skin->getFont();
                const int fontSize = kDefaultFontSize;
                int textX = boxX + boxSize + skin->getSize(DefaultSize::TextDistanceX);
                int textY = rectTop(mAbsoluteRect) +
                            (rectHeight(mAbsoluteRect) - font->getLineHeight(fontSize)) / 2;

                font->drawText(batch, mText, textX, textY, fontSize, textColor);
            }

            Element::draw();
        }

    } // namespace UI
} // namespace Aurora
