/** ****************************************************************************
  Aurora Engine - Log implementation.
**************************************************************************** */
#include "Aurora/Log.h"
#include <cstdio>
#include <cstdarg>

namespace Aurora
{

static Log::OutputHook gHook = nullptr;

static const char* levelPrefix(LogLevel level)
{
    switch (level)
    {
        case LOG_INFO:    return "[INFO]";
        case LOG_WARNING: return "[WARN]";
        case LOG_ERROR:   return "[ERROR]";
        case LOG_DEBUG:   return "[DEBUG]";
    }
    return "[?]";
}

void Log::vwrite(LogLevel level, const char* fmt, va_list args)
{
    char buffer[4096];
    vsnprintf(buffer, sizeof(buffer), fmt, args);
    buffer[sizeof(buffer) - 1] = '\0';

    if (gHook)
    {
        gHook(level, buffer);
    }
    else
    {
        std::fprintf(stderr, "%s %s\n", levelPrefix(level), buffer);
    }
}

void Log::info(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vwrite(LOG_INFO, fmt, args);
    va_end(args);
}

void Log::warning(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vwrite(LOG_WARNING, fmt, args);
    va_end(args);
}

void Log::error(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vwrite(LOG_ERROR, fmt, args);
    va_end(args);
}

void Log::debug(const char* fmt, ...)
{
    va_list args;
    va_start(args, fmt);
    vwrite(LOG_DEBUG, fmt, args);
    va_end(args);
}

void Log::setHook(OutputHook hook)
{
    gHook = hook;
}

} // namespace Aurora
