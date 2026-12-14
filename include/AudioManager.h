#pragma once
#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
#include <array>
#include <atomic>
#include <cstdint>
#include <string>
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
    MUS_MENU,
    MUS_CHASE,
    SFX_PICKUP,
    SFX_LOCKER,
    SFX_HEARTBEAT,
    SFX_AMB_CREAK,
    SFX_AMB_DRIP,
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
    void  setSuspended(bool suspended);

    void  setMusicVolume(float v);
    void  setSFXVolume(float v);

    // Procedurally generate simple beep (used when no audio files present)
    void  playTone(float freqHz, float durationSec, float vol = 0.5f);

private:
    AudioManager() = default;

    struct Voice {
        SLObjectItf object = nullptr;
        SLPlayItf play = nullptr;
        SLAndroidSimpleBufferQueueItf queue = nullptr;
        SLVolumeItf volume = nullptr;
        std::vector<int16_t> toneBuffer;
        const int16_t* data = nullptr;
        uint32_t byteCount = 0;
        int soundId = -1;
    };

    struct LoopVoice {
        SLObjectItf object = nullptr;
        SLPlayItf play = nullptr;
        SLAndroidSimpleBufferQueueItf queue = nullptr;
        SLVolumeItf volume = nullptr;
        std::atomic<bool> active{false};
        const int16_t* data = nullptr;
        uint32_t byteCount = 0;
        int soundId = -1;
        float gain = 1.0f;
    };

    SLObjectItf   m_engineObj   = nullptr;
    SLEngineItf   m_engine      = nullptr;
    SLObjectItf   m_outputMix   = nullptr;
    std::array<std::vector<int16_t>, static_cast<size_t>(SoundID::COUNT)> m_clips;
    std::array<Voice, 8> m_voices;
    std::array<LoopVoice, 2> m_loops;

    float m_musicVol = 0.7f;
    float m_sfxVol   = 1.0f;
    bool  m_initialized = false;
    bool  m_suspended = false;

    void loadClips();
    bool createVoice(Voice& voice);
    bool createLoopVoice(LoopVoice& voice);
    bool parseWav(const std::vector<uint8_t>& bytes, std::vector<int16_t>& pcm) const;
    bool hasClip(SoundID id) const;
    bool isPlaying(SoundID id) const;
    void playLoop(SoundID id, float volume);
    void setLoopVolume(LoopVoice& voice, float gain);
    static int loopChannel(SoundID id);
    static bool isLoopId(SoundID id);
    static void loopCallback(SLAndroidSimpleBufferQueueItf queue, void* context);
};

} // namespace TheWarden
