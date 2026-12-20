#include "pre.h"
#undef eglCreateWindowSurface
#undef eglSwapBuffers
#undef eglChooseConfig
#include <cstdio>
#include <cstdlib>
#include <vector>
#include <atomic>
#include <algorithm>
#include <thread>
#include <chrono>
#include <cstdint>
#include <cstring>
#include <pthread.h>
#include "Engine.h"
#include "AssetManager.h"
using namespace TheWarden;
struct ANativeWindow { int w, h; };
static const int W = 1920, H = 1080;
static std::atomic<long> g_frames{0}; static std::atomic<bool> g_save{false}; static const char* g_path = "f.ppm";
static std::atomic<unsigned long> g_hash{0};
extern "C" EGLSurface host_create_surface(EGLDisplay d, EGLConfig c) { const EGLint pa[] = {EGL_WIDTH, W, EGL_HEIGHT, H, EGL_NONE}; return eglCreatePbufferSurface(d, c, pa); }
extern "C" EGLBoolean host_choose(EGLDisplay d, const EGLint* a, EGLConfig* c, EGLint n, EGLint* m) {
    std::vector<EGLint> v; for (int i = 0; a[i] != EGL_NONE; i += 2) { v.push_back(a[i]); v.push_back(a[i] == EGL_SURFACE_TYPE ? EGL_PBUFFER_BIT : a[i+1]); } v.push_back(EGL_NONE);
    return eglChooseConfig(d, v.data(), c, n, m); }
static std::atomic<const char*> g_want{nullptr};
extern "C" EGLBoolean host_swap(EGLDisplay d, EGLSurface s) {
    static std::vector<uint8_t> px(W*H*4);
    ++g_frames;
    if (const char* nm = g_want.load()) {
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        char fn[128]; snprintf(fn, sizeof fn, "land_%s.ppm", nm);
        if (FILE* f = fopen(fn, "wb")) { fprintf(f, "P6\n%d %d\n255\n", W, H);
            for (int y = H - 1; y >= 0; --y) for (int x = 0; x < W; ++x) fwrite(&px[(y*W+x)*4], 1, 3, f); fclose(f); }
        g_want = nullptr;
    }
    if (g_frames % 5 == 0) {
        glReadPixels(0, 0, W, H, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        unsigned long hsh = 1469598103934665603ul; for (int i = 0; i < W*H*4; i += 61) { hsh ^= px[i]; hsh *= 1099511628211ul; } g_hash = hsh;
    }
    return eglSwapBuffers(d, s);
}
static int g_slow = 1;
#define SLEEP(ms) std::this_thread::sleep_for(std::chrono::milliseconds((ms)*g_slow))
static void shot(const char* name) { g_want = name; for (int i = 0; i < 400 && g_want.load(); ++i) SLEEP(10); printf("  screenshot %s\n", name); fflush(stdout); }
static void tap(Engine& e, float px, float py) { e.onTouchDown(0, px, py); SLEEP(60); e.onTouchUp(0, px, py); SLEEP(150); }
static const float U = 1.5f;                                   // px per UI unit at 1080p
static void ui(Engine& e, float ux, float uy) { tap(e, ux * U, uy * U); }
int main() {
    if (getenv("SLOW")) g_slow = atoi(getenv("SLOW"));
    AssetManager::get().setHostDir(getenv("ASSETS") ? getenv("ASSETS") : "assets");
    Engine& e = Engine::getInstance(); EngineConfig cfg; e.start(cfg);
    ANativeWindow w{W, H}; e.setWindow(&w, W, H); SLEEP(3000);
    printf("[1] frames after attach: %ld err='%s'\n", g_frames.load(), e.getLastError().c_str());
    shot("01_menu");
    const float UW = 1280.0f, UH = 720.0f;                       // 1920x1080 -> 1280x720 UI units
    // SETTINGS (3rd button) then back
    ui(e, UW*0.66f, UH*0.30f + 82*2 + 33); SLEEP(500); shot("02_settings");
    ui(e, UW*0.5f, UH*0.5f + 226 + 28); SLEEP(300);          // BACK
    // NEW GAME
    ui(e, UW*0.66f, UH*0.30f + 33); SLEEP(3500); shot("03_intro_cutscene");
    // skip cutscene (top right), then skip dialogues until chapter 5
    for (int i = 0; i < 14; ++i) { ui(e, UW*0.5f, 44); ui(e, UW - 105, UH - 158); ui(e, UW*0.5f, UH*0.85f); SLEEP(200); }
    SLEEP(2500); shot("04_after_story");
    unsigned long h0 = g_hash.load();
    // joystick: drag up on the left side for 2s
    e.onTouchDown(1, 300, 800); SLEEP(100); for (int i = 0; i < 10; ++i) { e.onTouchMove(1, 300, 800 - i * 12); SLEEP(40); }
    SLEEP(1800); e.onTouchUp(1, 300, 560); SLEEP(300);
    unsigned long h1 = g_hash.load(); printf("[2] view changed after joystick: %s\n", h0 != h1 ? "YES" : "NO");
    // camera swipe on the right side
    e.onTouchDown(2, 1100, 400); for (int i = 0; i < 12; ++i) { e.onTouchMove(2, 1100 + i * 40, 400); SLEEP(30); } e.onTouchUp(2, 1580, 400); SLEEP(300);
    unsigned long h2 = g_hash.load(); printf("[3] view changed after camera swipe: %s\n", h1 != h2 ? "YES" : "NO");
    shot("05_gameplay_hud");
    // JUMP button then crouch button (UI coords from layout: JUMP (dw-250, dh-80), DUCK (dw-110, dh-250))
    ui(e, UW - 250, UH - 80); SLEEP(150); shot("06_jump"); SLEEP(600);
    ui(e, UW - 110, UH - 250); SLEEP(600); shot("07_crouch");
    ui(e, UW - 110, UH - 250); SLEEP(300);
    // inventory (BAG) and pause
    ui(e, UW - 130, 56); SLEEP(500); shot("08_inventory"); ui(e, UW*0.5f + 410, UH*0.5f + 148); SLEEP(300);   // CLOSE
    ui(e, UW - 50, 56); SLEEP(500); shot("09_pause");
    ui(e, UW*0.5f, UH*0.5f - 130 + 76 + 31); SLEEP(400); shot("10_pause_settings");
    ui(e, UW*0.5f, UH*0.5f + 226 + 28); SLEEP(300);                                                          // BACK
    ui(e, UW*0.5f, UH*0.5f - 130 + 31); SLEEP(500);                                                          // RESUME
    long f0 = g_frames; SLEEP(1000); printf("[4] still rendering after resume: %s\n", g_frames > f0 ? "YES" : "NO");
    e.pause(); SLEEP(200); long f1 = g_frames; SLEEP(400); printf("[5] frames while paused: %ld\n", g_frames.load() - f1);
    e.setWindow(nullptr, 0, 0); ANativeWindow w2{W, H}; e.setWindow(&w2, W, H); e.resume(); SLEEP(1200);
    long f2 = g_frames; SLEEP(800); printf("[6] rendering after surface recreate: %s\n", g_frames > f2 ? "YES" : "NO");
    e.stop(); printf("done\n"); return 0;
}
