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
    const off_t length = AAsset_getLength(a);
    if (length < 0) { AAsset_close(a); LOGW("Invalid asset length: %s", path.c_str()); return false; }
    out.resize(static_cast<size_t>(length));
    size_t offset = 0;
    while (offset < out.size()) {
        const int read = AAsset_read(a, out.data() + offset, out.size() - offset);
        if (read <= 0) {
            AAsset_close(a);
            out.clear();
            LOGW("Incomplete asset read: %s", path.c_str());
            return false;
        }
        offset += static_cast<size_t>(read);
    }
    AAsset_close(a);
    return true;
}

bool AssetManager::readBinary(const std::string& path, std::vector<uint8_t>& out) {
    out.clear();
    if (!m_mgr) { LOGE("AssetManager not initialised"); return false; }
    AAsset* a = AAssetManager_open(m_mgr, path.c_str(), AASSET_MODE_BUFFER);
    if (!a) { LOGW("Asset not found: %s", path.c_str()); return false; }
    const off_t length = AAsset_getLength(a);
    if (length < 0) { AAsset_close(a); LOGW("Invalid asset length: %s", path.c_str()); return false; }
    out.resize(static_cast<size_t>(length));
    size_t offset = 0;
    while (offset < out.size()) {
        const int read = AAsset_read(a, out.data() + offset, out.size() - offset);
        if (read <= 0) {
            AAsset_close(a);
            out.clear();
            LOGW("Incomplete asset read: %s", path.c_str());
            return false;
        }
        offset += static_cast<size_t>(read);
    }
    AAsset_close(a);
    return true;
}

} // namespace TheWarden
