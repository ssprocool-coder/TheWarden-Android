#pragma once
#include <string>

namespace TheWarden {

// User settings, persisted to <filesDir>/settings.cfg (plain key=value text).
class Settings {
public:
    static Settings& get();

    float musicVol    = 0.7f;   // 0..1
    float sfxVol      = 1.0f;   // 0..1
    float lookSens    = 1.0f;   // 0.4..2.0 multiplier on camera swipe
    bool  invertY     = false;
    int   quality     = 1;      // 0 = low (old phones), 1 = medium, 2 = high
    bool  vibration   = true;

    void setDirectory(const std::string& dir) { m_path = dir + "/settings.cfg"; }
    bool load();                // missing/corrupt file -> defaults
    void save() const;
    void apply() const;         // push to audio / input

    // Quality presets (read by the renderer / world)
    float drawDistance() const { return quality == 0 ? 24.0f : quality == 1 ? 34.0f : 45.0f; }
    float propDistance() const { return quality == 0 ? 12.0f : quality == 1 ? 20.0f : 30.0f; }
    float renderScale()  const { return quality == 0 ? 0.6f  : quality == 1 ? 0.8f  : 1.0f; }
    bool  flashlightCone() const { return quality >= 1; }
    bool  blobShadows()    const { return quality >= 1; }
    bool  dustMotes()      const { return quality >= 2; }

    static const char* qualityName(int q) { return q == 0 ? "LOW" : q == 1 ? "MEDIUM" : "HIGH"; }

private:
    Settings() = default;
    std::string m_path;
};

} // namespace TheWarden
