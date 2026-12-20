#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <cstdint>
#include <string>
#include <unordered_map>
#include <vector>
#include <atomic>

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
    // Added with the asset pass (append-only: keep order stable)
    MUS_MENU,            // looping music (music channel)
    MUS_CHASE,           // looping chase music (music channel)
    SFX_PICKUP,
    SFX_LOCKER,
    SFX_HEARTBEAT,
    SFX_AMB_CREAK,       // random one-shot ambience
    SFX_AMB_DRIP,
    COUNT
};

class AudioManager {
public:
    static AudioManager& get();

    bool  init();
    void  shutdown();

    // AMB_* and MUS_* are loops on dedicated channels (one ambience + one music at a
    // time; starting another replaces it, starting the same one just updates volume).
    // Everything else is a one-shot on a pooled voice.  If a clip file is missing, a
    // one-shot falls back to a short synthesised tone and a loop is simply silent.
    void  playSound(SoundID id, float volume = 1.0f, bool loop = false);
    void  stopSound(SoundID id);
    void  stopAll();
    bool  isPlaying(SoundID id) const;
    bool  hasClip(SoundID id) const;
    void  setSuspended(bool s);          // Activity paused/resumed

    void  setMusicVolume(float v);
    void  setSFXVolume(float v);

    // Procedurally generate simple beep (used when no audio files present)
    void  playTone(float freqHz, float durationSec, float vol = 0.5f);

private:
    AudioManager() = default;

    SLObjectItf   m_engineObj   = nullptr;
    SLEngineItf   m_engine      = nullptr;
    SLObjectItf   m_outputMix   = nullptr;

    // Fixed pool of reusable players (the old code created a new OpenSL player
    // + heap buffer per tone and never freed them -> leak, and OpenSL fails
    // after ~32 live players).
    static constexpr int kVoices = 6;
    struct Voice {
        SLObjectItf                 obj  = nullptr;
        SLPlayItf                   play = nullptr;
        SLAndroidSimpleBufferQueueItf bq = nullptr;
        std::vector<int16_t>        pcm;
    };
    Voice m_voices[kVoices];
    bool  createVoice(Voice& v);

    // Looping channels (0 = ambience, 1 = music)
    struct LoopVoice {
        SLObjectItf                   obj  = nullptr;
        SLPlayItf                     play = nullptr;
        SLAndroidSimpleBufferQueueItf bq   = nullptr;
        SLVolumeItf                   vol  = nullptr;
        const int16_t*                data = nullptr;
        uint32_t                      bytes = 0;
        std::atomic<bool>             active{false};
        int                           id = -1;
        float                         gain = 1.0f;
    };
    LoopVoice m_loops[2];
    bool  createLoopVoice(LoopVoice& v);
    void  setLoopVolume(LoopVoice& v, float gain);
    static void loopCallback(SLAndroidSimpleBufferQueueItf bq, void* ctx);

    std::vector<int16_t> m_clips[(int)SoundID::COUNT];
    void  loadClips();
    static bool parseWav(const std::vector<uint8_t>& b, std::vector<int16_t>& out);
    bool  m_suspended = false;

    float m_musicVol = 0.7f;
    float m_sfxVol   = 1.0f;

    bool  m_initialized = false;
};

} // namespace TheWarden
