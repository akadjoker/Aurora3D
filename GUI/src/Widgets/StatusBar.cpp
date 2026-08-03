#include "Aurora/UI/Widgets/StatusBar.h"
#include "Aurora/UI/Environment.h"
#include "Aurora/UI/Skin.h"
#include "Aurora/Batch.h"

namespace Aurora
{
namespace UI
{

StatusBar::StatusBar(Environment* env, Element* parent, int id, int height)
    : Element(env, parent, id, IntRect(0, 0, 0, height))
    , mContent(nullptr)
{
    setType(ElementType::StatusBar);

    int parentWidth = mParent ? mParent->getRelativeRect().width : height;
    int parentHeight = mParent ? mParent->getRelativeRect().height : height;
    setRelativeRect(IntRect(0, parentHeight - height, parentWidth, height));

    // Left+right+bottom anchored, top left alone: stretches full width and
    // stays pinned to the bottom edge, but keeps its own fixed height.
    setAnchors(true, false, true, true);

    mContent = new Element(mEnvironment, this, -1, IntRect(6, 0, Max(0, parentWidth - 12), height));
}

void StatusBar::draw()
{
    if (!mVisible)
        return;

    Skin* skin = mEnvironment->getSkin();
    BatchRenderer* batch = mEnvironment->getBatchRenderer();
    if (!skin || !batch)
        return;
    applyClip(batch);

    skin->draw2DRectangle(skin->getColor(DefaultColor::ActiveCaption), mAbsoluteRect, &mAbsoluteClippingRect);

    Element::draw();
}

void StatusBar::stackContentHorizontally(int padding, int gap)
{
    stackHorizontally(mContent, padding, gap);
}

} // namespace UI
} // namespace Aurora
