#pragma once
#include <android/asset_manager.h>
#include <cstdint>
#include <string>
#include <vector>

namespace TheWarden {

class AssetManager {
public:
    static AssetManager& get();
    void setNativeManager(AAssetManager* mgr) { m_mgr = mgr; }

    // Read entire asset into string
    bool readText  (const std::string& path, std::string& out);
    // Read entire asset into bytes
    bool readBinary(const std::string& path, std::vector<uint8_t>& out);

    AAssetManager* nativeMgr() const { return m_mgr; }

private:
    AssetManager() = default;
    AAssetManager* m_mgr = nullptr;
};

} // namespace TheWarden
