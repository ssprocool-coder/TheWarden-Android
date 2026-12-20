#include "AssetManager.h"
#include "Logger.h"
#include <cstdio>
#include <cstring>

namespace TheWarden {

AssetManager& AssetManager::get() {
    static AssetManager inst;
    return inst;
}

bool AssetManager::readHost(const std::string& path, std::vector<uint8_t>& out) {
    if (m_hostDir.empty()) return false;
    std::string full = m_hostDir + "/" + path;
    FILE* f = std::fopen(full.c_str(), "rb");
    if (!f) return false;
    std::fseek(f, 0, SEEK_END); long n = std::ftell(f); std::fseek(f, 0, SEEK_SET);
    if (n < 0) { std::fclose(f); return false; }
    out.resize((size_t)n);
    size_t got = n ? std::fread(out.data(), 1, (size_t)n, f) : 0;
    std::fclose(f);
    return got == (size_t)n;
}

bool AssetManager::readText(const std::string& path, std::string& out) {
    std::vector<uint8_t> b;
    if (!readBinary(path, b)) return false;
    out.assign(b.begin(), b.end());
    return true;
}

bool AssetManager::readBinary(const std::string& path, std::vector<uint8_t>& out) {
    if (m_mgr) {
        AAsset* a = AAssetManager_open(m_mgr, path.c_str(), AASSET_MODE_BUFFER);
        if (a) {
            size_t sz = (size_t)AAsset_getLength(a);
            out.resize(sz);
            int got = sz ? AAsset_read(a, out.data(), sz) : 0;
            AAsset_close(a);
            if ((size_t)got == sz) return true;
            LOGW("Asset short read: %s", path.c_str());
            return false;
        }
    }
    if (readHost(path, out)) return true;
    LOGW("Asset not found: %s", path.c_str());
    return false;
}

bool AssetManager::exists(const std::string& path) {
    if (m_mgr) {
        AAsset* a = AAssetManager_open(m_mgr, path.c_str(), AASSET_MODE_UNKNOWN);
        if (a) { AAsset_close(a); return true; }
    }
    std::vector<uint8_t> tmp;
    return !m_hostDir.empty() && readHost(path, tmp);
}

void AssetManager::logAssetReport() {
    if (!m_mgr) { LOGW("Asset report: no AAssetManager"); return; }
    static const char* dirs[] = {"textures", "models", "audio", "ui"};
    int total = 0;
    for (const char* d : dirs) {
        AAssetDir* dir = AAssetManager_openDir(m_mgr, d);
        int n = 0;
        if (dir) {
            while (AAssetDir_getNextFileName(dir)) ++n;
            AAssetDir_close(dir);
        }
        LOGI("assets/%s: %d file(s)", d, n);
        total += n;
    }
    if (total == 0)
        LOGW("No game assets are packaged in the APK. The game still runs (procedural geometry, flat colours, "
             "synthesised tones) but looks and sounds like the prototype. Check android/app/build.gradle assets.srcDirs.");
}

} // namespace TheWarden
