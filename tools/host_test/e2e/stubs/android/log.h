#pragma once
#include <cstdarg>
#include <cstdio>
enum { ANDROID_LOG_DEBUG=3, ANDROID_LOG_INFO=4, ANDROID_LOG_WARN=5, ANDROID_LOG_ERROR=6 };
inline int __android_log_vprint(int prio, const char* tag, const char* fmt, va_list ap){
    const char* p = prio==6?"E":prio==5?"W":prio==4?"I":"D";
    fprintf(stderr, "%s/%s: ", p, tag); vfprintf(stderr, fmt, ap); fputc('\n', stderr); return 0; }
inline int __android_log_print(int prio, const char* tag, const char* fmt, ...){
    va_list ap; va_start(ap, fmt); __android_log_vprint(prio, tag, fmt, ap); va_end(ap); return 0; }
