#include "Settings.h"
#include "AudioManager.h"
#include "InputManager.h"
#include "Logger.h"
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <algorithm>

namespace TheWarden {

Settings& Settings::get() { static Settings s; return s; }

static float clamp01(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

bool Settings::load() {
    if (m_path.empty()) return false;
    FILE* f = fopen(m_path.c_str(), "r");
    if (!f) { LOGI("No settings file yet (defaults)"); return false; }
    char line[128];
    while (fgets(line, sizeof line, f)) {
        char* eq = strchr(line, '=');
        if (!eq) continue;
        *eq = 0; const char* k = line; const char* v = eq + 1;
        if      (!strcmp(k, "music"))     musicVol  = clamp01((float)atof(v), 0.0f, 1.0f);
        else if (!strcmp(k, "sfx"))       sfxVol    = clamp01((float)atof(v), 0.0f, 1.0f);
        else if (!strcmp(k, "look"))      lookSens  = clamp01((float)atof(v), 0.4f, 2.0f);
        else if (!strcmp(k, "invertY"))   invertY   = atoi(v) != 0;
        else if (!strcmp(k, "quality"))   quality   = (int)clamp01((float)atoi(v), 0.0f, 2.0f);
        else if (!strcmp(k, "vibration")) vibration = atoi(v) != 0;
    }
    fclose(f);
    LOGI("Settings loaded (quality %d, music %.2f, sfx %.2f, look %.2f)", quality, musicVol, sfxVol, lookSens);
    return true;
}

void Settings::save() const {
    if (m_path.empty()) return;
    FILE* f = fopen(m_path.c_str(), "w");
    if (!f) { LOGW("Cannot write settings file %s", m_path.c_str()); return; }
    fprintf(f, "music=%.3f\nsfx=%.3f\nlook=%.3f\ninvertY=%d\nquality=%d\nvibration=%d\n",
            musicVol, sfxVol, lookSens, invertY ? 1 : 0, quality, vibration ? 1 : 0);
    fclose(f);
}

void Settings::apply() const {
    AudioManager::get().setMusicVolume(musicVol);
    AudioManager::get().setSFXVolume(sfxVol);
    InputManager::get().lookSensitivity = lookSens * (invertY ? 1.0f : 1.0f);
}

} // namespace TheWarden
