#pragma once
#include <cstdarg>
#include <cstdio>
enum { ANDROID_LOG_DEBUG=3, ANDROID_LOG_INFO=4, ANDROID_LOG_WARN=5, ANDROID_LOG_ERROR=6 };
inline int __android_log_vprint(int p,const char*t,const char*f,va_list a){ fprintf(stderr,"[%d %s] ",p,t); vfprintf(stderr,f,a); fputc('\n',stderr); return 0;}
inline int __android_log_print(int p,const char*t,const char*f,...){ va_list a; va_start(a,f); __android_log_vprint(p,t,f,a); va_end(a); return 0;}
