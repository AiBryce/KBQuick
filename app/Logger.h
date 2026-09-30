#pragma once

#if KBQUICK_ENABLE_LOGGING

#include <spdlog/spdlog.h>

namespace KBQuick
{
    void InitLogger();
}

#define KB_LOG_TRACE(...) SPDLOG_TRACE(__VA_ARGS__)
#define KB_LOG_DEBUG(...) SPDLOG_DEBUG(__VA_ARGS__)
#define KB_LOG_INFO(...) SPDLOG_INFO(__VA_ARGS__)
#define KB_LOG_WARN(...) SPDLOG_WARN(__VA_ARGS__)
#define KB_LOG_ERROR(...) SPDLOG_ERROR(__VA_ARGS__)
#define KB_LOG_CRITICAL(...) SPDLOG_CRITICAL(__VA_ARGS__)

// initialize the logger
#define KB_LOG_INIT() KBQuick::InitLogger()

#else

#define KB_LOG_TRACE(...) ((void)0)
#define KB_LOG_DEBUG(...) ((void)0)
#define KB_LOG_INFO(...) ((void)0)
#define KB_LOG_WARN(...) ((void)0)
#define KB_LOG_ERROR(...) ((void)0)
#define KB_LOG_CRITICAL(...) ((void)0)
#define KB_LOG_INIT() ((void)0)

#endif
