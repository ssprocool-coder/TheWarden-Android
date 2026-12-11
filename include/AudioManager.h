#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <string>
#include <unordered_map>
#include <vector>

namespace TheWarden {

enum class SoundID {
    // Ambient
    AMB_SCHOOL_NIGHT,
    AMB_UNDERGROUND,
    // Footsteps
    SFX_FOOTSTEP_WOOD,
    SFX_FOOTSTEP_CONCRETE,
    // Granny
    SFX_GRANNY_WALK,
    SFX_GRANNY_ALERT,
    SFX_GRANNY_BAT_SWING,
    // Player
    SFX_PLAYER_HIT,
    SFX_PLAYER_FAINT,
    // Doors
    SFX_DOOR_OPEN,
    SFX_DOOR_LOCKED,
    SFX_DOOR_CREAK,
    // Puzzles
    SFX_PUZZLE_SUCCESS,
    SFX_PUZZLE_FAIL,
    SFX_SWITCH_CLICK,
    SFX_GENERATOR_START,
    // Story
    SFX_POLICE_SIREN,
    SFX_STUDENT_CRY,
    SFX_REUNION,
    // UI
    SFX_UI_CLICK,
    SFX_UI_MENU,
    COUNT
};

class AudioManager {
public:
    static AudioManager& get();

    bool  init();
    void  shutdown();

    void  playSound(SoundID id, float volume = 1.0f, bool loop = false);
    void  stopSound(SoundID id);
    void  stopAll();

    void  setMusicVolume(float v);
    void  setSFXVolume(float v);

    // Procedurally generate simple beep (used when no audio files present)
    void  playTone(float freqHz, float durationSec, float vol = 0.5f);

private:
    AudioManager() = default;

    SLObjectItf   m_engineObj   = nullptr;
    SLEngineItf   m_engine      = nullptr;
    SLObjectItf   m_outputMix   = nullptr;

    float m_musicVol = 0.7f;
    float m_sfxVol   = 1.0f;

    bool  m_initialized = false;
};

} // namespace TheWarden
