#include "AssetManager.h"
#include "Logger.h"
#include <cstring>

namespace TheWarden {

AssetManager& AssetManager::get() {
    static AssetManager inst;
    return inst;
}

bool AssetManager::readText(const std::string& path, std::string& out) {
    if (!m_mgr) { LOGE("AssetManager not initialised"); return false; }
    AAsset* a = AAssetManager_open(m_mgr, path.c_str(), AASSET_MODE_BUFFER);
    if (!a) { LOGW("Asset not found: %s", path.c_str()); return false; }
    size_t sz = (size_t)AAsset_getLength(a);
    out.resize(sz);
    AAsset_read(a, &out[0], sz);
    AAsset_close(a);
    return true;
}

bool AssetManager::readBinary(const std::string& path, std::vector<uint8_t>& out) {
    if (!m_mgr) return false;
    AAsset* a = AAssetManager_open(m_mgr, path.c_str(), AASSET_MODE_BUFFER);
    if (!a) return false;
    size_t sz = (size_t)AAsset_getLength(a);
    out.resize(sz);
    AAsset_read(a, out.data(), sz);
    AAsset_close(a);
    return true;
}

} // namespace TheWarden
