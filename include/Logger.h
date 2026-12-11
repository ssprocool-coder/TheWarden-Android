#pragma once
#include <android/log.h>
#include <string>

#define LOG_TAG "TheWarden"

#define LOGI(...) __android_log_print(ANDROID_LOG_INFO,  LOG_TAG, __VA_ARGS__)
#define LOGW(...) __android_log_print(ANDROID_LOG_WARN,  LOG_TAG, __VA_ARGS__)
#define LOGE(...) __android_log_print(ANDROID_LOG_ERROR, LOG_TAG, __VA_ARGS__)
#define LOGD(...) __android_log_print(ANDROID_LOG_DEBUG, LOG_TAG, __VA_ARGS__)

namespace TheWarden {

class Logger {
public:
    static void info (const char* fmt, ...);
    static void warn (const char* fmt, ...);
    static void error(const char* fmt, ...);
    static void debug(const char* fmt, ...);
};

} // namespace TheWarden
