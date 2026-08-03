#include "Aurora/UI/Layout.h"
#include "Aurora/UI/Types.h"

namespace Aurora
{
namespace UI
{

void HorizontalLayout::apply(Element* container)
{
    stackHorizontally(container, mPadding, mGap);
}

void VerticalLayout::apply(Element* container)
{
    stackVertically(container, mPadding, mGap);
}

} // namespace UI
} // namespace Aurora
