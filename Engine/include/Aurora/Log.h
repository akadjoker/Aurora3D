/** ****************************************************************************
  Aurora Engine - platform independent logging.
**************************************************************************** */
#ifndef __Aurora_Log_H__
#define __Aurora_Log_H__

#include <cstdarg>

namespace Aurora
{

enum LogLevel
{
    LOG_INFO = 0,
    LOG_WARNING,
    LOG_ERROR,
    LOG_DEBUG
};

class Log
{
public:
    static void info(const char* fmt, ...);
    static void warning(const char* fmt, ...);
    static void error(const char* fmt, ...);
    static void debug(const char* fmt, ...);

    using OutputHook = void (*)(LogLevel level, const char* message);
    static void setHook(OutputHook hook);

private:
    static void vwrite(LogLevel level, const char* fmt, va_list args);
};

} // namespace Aurora

#endif
