#include "Aurora/UI/Types.h"

#if defined(_WIN32)
    #include <windows.h>
#else
    #include <time.h>
#endif

namespace Aurora
{
namespace UI
{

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
