#pragma once
#include <jni.h>
#include <android/asset_manager.h>
inline AAssetManager* AAssetManager_fromJava(JNIEnv*,jobject){return nullptr;}
