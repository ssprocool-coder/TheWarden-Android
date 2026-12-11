#include "AudioManager.h"
#include "Logger.h"
#include <cmath>
#include <cstring>

namespace TheWarden {

AudioManager& AudioManager::get() {
    static AudioManager inst;
    return inst;
}

bool AudioManager::init() {
    SLresult res;

    // Create engine
    res = slCreateEngine(&m_engineObj, 0, nullptr, 0, nullptr, nullptr);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL engine create failed"); return false; }

    res = (*m_engineObj)->Realize(m_engineObj, SL_BOOLEAN_FALSE);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL engine realize failed"); return false; }

    res = (*m_engineObj)->GetInterface(m_engineObj, SL_IID_ENGINE, &m_engine);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL engine interface failed"); return false; }

    // Create output mix
    const SLInterfaceID ids[] = {};
    const SLboolean     req[] = {};
    res = (*m_engine)->CreateOutputMix(m_engine, &m_outputMix, 0, ids, req);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL output mix failed"); return false; }

    res = (*m_outputMix)->Realize(m_outputMix, SL_BOOLEAN_FALSE);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL output mix realize failed"); return false; }

    m_initialized = true;
    LOGI("AudioManager initialised (OpenSL ES)");
    return true;
}

void AudioManager::shutdown() {
    if (!m_initialized) return;
    if (m_outputMix) { (*m_outputMix)->Destroy(m_outputMix); m_outputMix = nullptr; }
    if (m_engineObj) { (*m_engineObj)->Destroy(m_engineObj); m_engineObj = nullptr; }
    m_engine      = nullptr;
    m_initialized = false;
    LOGI("AudioManager shutdown");
}

// Simplified: sounds are played as procedural tones.
// A full implementation would load PCM assets from the APK.
void AudioManager::playSound(SoundID id, float volume, bool /*loop*/) {
    if (!m_initialized) return;
    // Map sound IDs to approximate frequencies for the procedural tone fallback
    static const float FREQ_MAP[] = {
        55.0f,   // AMB_SCHOOL_NIGHT
        40.0f,   // AMB_UNDERGROUND
        300.0f,  // SFX_FOOTSTEP_WOOD
        200.0f,  // SFX_FOOTSTEP_CONCRETE
        180.0f,  // SFX_GRANNY_WALK
        880.0f,  // SFX_GRANNY_ALERT
        120.0f,  // SFX_GRANNY_BAT_SWING
        200.0f,  // SFX_PLAYER_HIT
        150.0f,  // SFX_PLAYER_FAINT
        440.0f,  // SFX_DOOR_OPEN
        280.0f,  // SFX_DOOR_LOCKED
        320.0f,  // SFX_DOOR_CREAK
        880.0f,  // SFX_PUZZLE_SUCCESS
        220.0f,  // SFX_PUZZLE_FAIL
        660.0f,  // SFX_SWITCH_CLICK
        110.0f,  // SFX_GENERATOR_START
        700.0f,  // SFX_POLICE_SIREN
        500.0f,  // SFX_STUDENT_CRY
        600.0f,  // SFX_REUNION
        440.0f,  // SFX_UI_CLICK
        330.0f,  // SFX_UI_MENU
    };
    int idx = (int)id;
    if (idx >= 0 && idx < (int)(sizeof(FREQ_MAP)/sizeof(float))) {
        playTone(FREQ_MAP[idx], 0.12f, volume * m_sfxVol);
    }
}

void AudioManager::stopSound(SoundID /*id*/) {}
void AudioManager::stopAll() {}
void AudioManager::setMusicVolume(float v) { m_musicVol = v; }
void AudioManager::setSFXVolume  (float v) { m_sfxVol   = v; }

void AudioManager::playTone(float freqHz, float durationSec, float vol) {
    if (!m_initialized || !m_engine) return;

    const int   SAMPLE_RATE = 44100;
    const int   numSamples  = (int)(SAMPLE_RATE * durationSec);
    auto* buf = new int16_t[numSamples];

    for (int i = 0; i < numSamples; ++i) {
        float t   = (float)i / SAMPLE_RATE;
        float env = (t < 0.01f) ? t/0.01f
                  : (t > durationSec-0.01f) ? (durationSec-t)/0.01f : 1.0f;
        buf[i] = (int16_t)(std::sin(2.0f * 3.14159f * freqHz * t) * 32767.0f * vol * env);
    }

    // Create buffer queue player
    SLDataLocator_AndroidSimpleBufferQueue bqLoc = {
        SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 1
    };
    SLDataFormat_PCM fmt = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_44_1,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource audioSrc = {&bqLoc, &fmt};

    SLDataLocator_OutputMix outLoc = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink   audioSnk = {&outLoc, nullptr};

    const SLInterfaceID ids[]  = {SL_IID_BUFFERQUEUE};
    const SLboolean     req[]  = {SL_BOOLEAN_TRUE};
    SLObjectItf playerObj = nullptr;
    if ((*m_engine)->CreateAudioPlayer(m_engine, &playerObj,
                                       &audioSrc, &audioSnk, 1, ids, req)
        != SL_RESULT_SUCCESS) {
        delete[] buf;
        return;
    }
    (*playerObj)->Realize(playerObj, SL_BOOLEAN_FALSE);

    SLPlayItf        playItf  = nullptr;
    SLBufferQueueItf queueItf = nullptr;
    (*playerObj)->GetInterface(playerObj, SL_IID_PLAY,        &playItf);
    (*playerObj)->GetInterface(playerObj, SL_IID_BUFFERQUEUE,  &queueItf);

    (*queueItf)->Enqueue(queueItf, buf, (SLuint32)(numSamples * sizeof(int16_t)));
    (*playItf)->SetPlayState(playItf, SL_PLAYSTATE_PLAYING);

    // Note: in production this would be async with a callback to delete buf+playerObj.
    // For this build, we accept the slight memory cost per short tone.
    // A full system would use a pool of pre-created players.
    (void)durationSec;
}

} // namespace TheWarden
