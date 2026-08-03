#include "Aurora/UI/Types.h"
#include "Aurora/UI/Element.h"

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <time.h>
#endif

namespace Aurora
{
namespace UI
{

void stackVertically(Element* container, int padding, int gap)
{
    if (!container)
        return;

    int y = padding;
    int w = Max(0, container->getRelativeRect().width - 2 * padding);
    for (Element* child : container->getChildren())
    {
        IntRect r = child->getRelativeRect();
        child->setRelativeRect(IntRect(padding, y, w, r.height));
        y += r.height + gap;
    }
}

void stackHorizontally(Element* container, int padding, int gap)
{
    if (!container)
        return;

    int x = padding;
    int h = Max(0, container->getRelativeRect().height - 2 * padding);
    for (Element* child : container->getChildren())
    {
        IntRect r = child->getRelativeRect();
        child->setRelativeRect(IntRect(x, padding, r.width, h));
        x += r.width + gap;
    }
}

double nowMs()
{
#if defined(_WIN32)
    return static_cast<double>(GetTickCount64());
#else
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return ts.tv_sec * 1000.0 + ts.tv_nsec / 1000000.0;
#endif
}

} // namespace UI
} // namespace Aurora
