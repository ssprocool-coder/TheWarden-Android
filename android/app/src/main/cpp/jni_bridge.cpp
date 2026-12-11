#include <jni.h>
#include <android/native_window.h>
#include <android/native_window_jni.h>
#include <android/asset_manager_jni.h>
#include "Engine.h"
#include "AssetManager.h"
#include "Logger.h"

using namespace TheWarden;

extern "C" {

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeInit(
        JNIEnv* env, jclass /*clazz*/,
        jobject surface,
        jobject assetManager,
        jint width, jint height)
{
    LOGI("nativeInit %d x %d", width, height);

    AAssetManager* am = AAssetManager_fromJava(env, assetManager);
    AssetManager::get().setNativeManager(am);

    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) { LOGE("nativeInit: null window"); return; }

    EngineConfig cfg;
    cfg.screenWidth  = width;
    cfg.screenHeight = height;
    cfg.debugMode    = false;

    if (!Engine::getInstance().init(window, cfg)) {
        LOGE("Engine::init failed!");
    }
    ANativeWindow_release(window);
}

// Called by Java when Android gives us a new Surface after a pause/resume cycle.
// The EGL context and all GPU resources are preserved; only the window surface
// is recreated.
JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeSurfaceChanged(
        JNIEnv* env, jclass /*clazz*/,
        jobject surface, jint width, jint height)
{
    LOGI("nativeSurfaceChanged %d x %d", width, height);
    ANativeWindow* window = ANativeWindow_fromSurface(env, surface);
    if (!window) { LOGE("nativeSurfaceChanged: null window"); return; }
    Engine::getInstance().handleSurfaceChanged(window, width, height);
    ANativeWindow_release(window);
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeStep(JNIEnv* /*env*/, jclass /*clazz*/)
{
    static float dt = 0.016f;
    Engine::getInstance().update(dt);
    Engine::getInstance().render();
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativePause(JNIEnv* /*env*/, jclass /*clazz*/)
{
    LOGI("nativePause");
    Engine::getInstance().pause();
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeResume(JNIEnv* /*env*/, jclass /*clazz*/)
{
    LOGI("nativeResume");
    Engine::getInstance().resume();
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeDestroy(JNIEnv* /*env*/, jclass /*clazz*/)
{
    LOGI("nativeDestroy");
    Engine::getInstance().shutdown();
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeTouchDown(
        JNIEnv* /*env*/, jclass /*clazz*/, jint id, jfloat x, jfloat y)
{
    Engine::getInstance().onTouchDown(id, x, y);
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeTouchMove(
        JNIEnv* /*env*/, jclass /*clazz*/, jint id, jfloat x, jfloat y)
{
    Engine::getInstance().onTouchMove(id, x, y);
}

JNIEXPORT void JNICALL
Java_com_thewarden_MainActivity_nativeTouchUp(
        JNIEnv* /*env*/, jclass /*clazz*/, jint id, jfloat x, jfloat y)
{
    Engine::getInstance().onTouchUp(id, x, y);
}

} // extern "C"
