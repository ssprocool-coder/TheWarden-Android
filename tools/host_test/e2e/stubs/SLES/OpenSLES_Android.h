#pragma once
#include "OpenSLES.h"
#define SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE 0x800007BDu
struct SLDataLocator_AndroidSimpleBufferQueue { SLuint32 locatorType; SLuint32 numBuffers; };
struct SLAndroidSimpleBufferQueueState_ { SLuint32 count, index; };
typedef SLAndroidSimpleBufferQueueState_ SLAndroidSimpleBufferQueueState;
struct SLAndroidSimpleBufferQueueItf_; typedef const SLAndroidSimpleBufferQueueItf_* const* SLAndroidSimpleBufferQueueItf;
typedef void (*slAndroidSimpleBufferQueueCallback)(SLAndroidSimpleBufferQueueItf, void*);
struct SLAndroidSimpleBufferQueueItf_ {
  SLresult (*RegisterCallback)(SLAndroidSimpleBufferQueueItf, slAndroidSimpleBufferQueueCallback, void*);
  SLresult (*Enqueue)(SLAndroidSimpleBufferQueueItf, const void*, SLuint32);
  SLresult (*Clear)(SLAndroidSimpleBufferQueueItf);
  SLresult (*GetState)(SLAndroidSimpleBufferQueueItf, SLAndroidSimpleBufferQueueState*);
};
extern const SLInterfaceID SL_IID_ANDROIDSIMPLEBUFFERQUEUE;
