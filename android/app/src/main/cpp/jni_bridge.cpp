#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/asset_manager_jni.h>
#include "Engine.h"
#include "AssetManager.h"
#include "ChapterManager.h"
#include "Settings.h"
#include "Logger.h"

using namespace TheWarden;

// Keeps the Java AssetManager alive: AAssetManager_fromJava() is only valid
// while the Java object is not garbage collected.
static jobject g_assetMgrRef = nullptr;

extern "C" {

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeStart(JNIEnv* env, jclass, jobject assetManager, jstring filesDir)
{
    LOGI("nativeStart");
    if (g_assetMgrRef) { env->DeleteGlobalRef(g_assetMgrRef); g_assetMgrRef = nullptr; }
    if (assetManager) {
        g_assetMgrRef = env->NewGlobalRef(assetManager);
        AssetManager::get().setNativeManager(AAssetManager_fromJava(env, g_assetMgrRef));
    }
    if (filesDir) {
        const char* d = env->GetStringUTFChars(filesDir, nullptr);
        if (d) { SaveSystem::get().setDirectory(d); Settings::get().setDirectory(d); Settings::get().load(); env->ReleaseStringUTFChars(filesDir, d); }
    }
    EngineConfig cfg;
    cfg.debugMode = false;
    Engine::getInstance().start(cfg);   // render thread; EGL/GL are created there
}

// Surface created/changed (first time, resize, or recreated after resume).
JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeSurfaceChanged(JNIEnv* env, jclass, jobject surface, jint w, jint h)
{
    LOGI("nativeSurfaceChanged %d x %d", w, h);
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) { LOGE("nativeSurfaceChanged: null window"); return; }
    Engine::getInstance().setWindow(window, w, h);   // engine owns the reference now
}

// Blocks until the render thread has released the window.
JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeSurfaceDestroyed(JNIEnv*, jclass)
{
    LOGI("nativeSurfaceDestroyed");
    Engine::getInstance().setWindow(nullptr, 0, 0);
}

JNIEXPORT jfloat JNICALL
Java_com_thewarden_MainActivity_nativeGetRenderScale(JNIEnv*, jclass) { return (jfloat)Settings::get().renderScale(); }

JNIEXPORT jboolean JNICALL
Java_com_thewarden_MainActivity_nativeConsumeQuit(JNIEnv*, jclass) { return Engine::getInstance().consumeQuitRequest() ? JNI_TRUE : JNI_FALSE; }

JNIEXPORT void JNICALL Java_com_thewarden_MainActivity_nativePause(JNIEnv*, jclass)  { Engine::getInstance().pause(); }
JNIEXPORT void JNICALL Java_com_thewarden_MainActivity_nativeResume(JNIEnv*, jclass) { Engine::getInstance().resume(); }

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeStop(JNIEnv* env, jclass)
{
    LOGI("nativeStop");
    Engine::getInstance().stop();
    AssetManager::get().setNativeManager(nullptr);
    if (g_assetMgrRef) { env->DeleteGlobalRef(g_assetMgrRef); g_assetMgrRef = nullptr; }
}

JNIEXPORT jstring JNICALL
Java_com_thewarden_MainActivity_nativeGetLastError(JNIEnv* env, jclass)
{
    std::string e = Engine::getInstance().getLastError();
    return e.empty() ? nullptr : env->NewStringUTF(e.c_str());
}

JNIEXPORT void JNICALL Java_com_thewarden_MainActivity_nativeTouchDown(JNIEnv*, jclass, jint id, jfloat x, jfloat y) { Engine::getInstance().onTouchDown(id, x, y); }
JNIEXPORT void JNICALL Java_com_thewarden_MainActivity_nativeTouchMove(JNIEnv*, jclass, jint id, jfloat x, jfloat y) { Engine::getInstance().onTouchMove(id, x, y); }
JNIEXPORT void JNICALL Java_com_thewarden_MainActivity_nativeTouchUp  (JNIEnv*, jclass, jint id, jfloat x, jfloat y) { Engine::getInstance().onTouchUp(id, x, y); }

} // extern "C"
