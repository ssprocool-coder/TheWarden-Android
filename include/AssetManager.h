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

    // True if the asset can be opened (APK asset, or the optional host directory).
    bool exists(const std::string& path);

    // Development/host-test only: also look for assets in this directory when the
    // APK asset manager is unavailable or does not contain the file.  Never set on Android.
    void setHostDir(const std::string& dir) { m_hostDir = dir; }

    // Logs how many assets are packaged (and warns clearly if none).
    void logAssetReport();

private:
    AssetManager() = default;
    AAssetManager* m_mgr = nullptr;
    std::string    m_hostDir;
    bool readHost(const std::string& path, std::vector<uint8_t>& out);
};

} // namespace TheWarden
