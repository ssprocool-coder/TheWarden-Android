#include "AudioManager.h"
#include "Logger.h"
#include "AssetManager.h"
#include <algorithm>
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
    res = (*m_engine)->CreateOutputMix(m_engine, &m_outputMix, 0, nullptr, nullptr);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL output mix failed"); return false; }

    res = (*m_outputMix)->Realize(m_outputMix, SL_BOOLEAN_FALSE);
    if (res != SL_RESULT_SUCCESS) { LOGE("OpenSL output mix realize failed"); return false; }

    m_initialized = true;
    loadClips();
    LOGI("AudioManager initialised (OpenSL ES)");
    return true;
}

void AudioManager::shutdown() {
    if (!m_initialized) return;
    for (LoopVoice& v : m_loops) {
        v.active.store(false);
        if (v.obj) (*v.obj)->Destroy(v.obj);
        v.obj = nullptr; v.play = nullptr; v.bq = nullptr; v.vol = nullptr; v.data = nullptr; v.id = -1;
    }
    for (Voice& v : m_voices) {
        if (v.obj) (*v.obj)->Destroy(v.obj);
        v = Voice();
    }
    for (auto& c : m_clips) { c.clear(); c.shrink_to_fit(); }
    m_suspended = false;
    if (m_outputMix) { (*m_outputMix)->Destroy(m_outputMix); m_outputMix = nullptr; }
    if (m_engineObj) { (*m_engineObj)->Destroy(m_engineObj); m_engineObj = nullptr; }
    m_engine      = nullptr;
    m_initialized = false;
    LOGI("AudioManager shutdown");
}

// ── Clip table (assets/audio/*.wav: 22050 Hz, mono, 16-bit PCM) ──────────────
static const char* kClipFile[(int)SoundID::COUNT] = {
    "audio/amb_school_night.wav",   // AMB_SCHOOL_NIGHT
    "audio/amb_underground.wav",    // AMB_UNDERGROUND
    "audio/footstep_wood.wav",      // SFX_FOOTSTEP_WOOD
    "audio/footstep_concrete.wav",  // SFX_FOOTSTEP_CONCRETE
    "audio/granny_walk.wav",        // SFX_GRANNY_WALK
    "audio/granny_alert.wav",       // SFX_GRANNY_ALERT
    "audio/bat_swing.wav",          // SFX_GRANNY_BAT_SWING
    "audio/player_hit.wav",         // SFX_PLAYER_HIT
    "audio/player_faint.wav",       // SFX_PLAYER_FAINT
    "audio/door_open.wav",          // SFX_DOOR_OPEN
    "audio/door_locked.wav",        // SFX_DOOR_LOCKED
    "audio/door_creak.wav",         // SFX_DOOR_CREAK
    "audio/puzzle_success.wav",     // SFX_PUZZLE_SUCCESS
    "audio/puzzle_fail.wav",        // SFX_PUZZLE_FAIL
    "audio/switch_click.wav",       // SFX_SWITCH_CLICK
    "audio/generator_start.wav",    // SFX_GENERATOR_START
    "audio/police_siren.wav",       // SFX_POLICE_SIREN
    "audio/student_cry.wav",        // SFX_STUDENT_CRY
    "audio/reunion.wav",            // SFX_REUNION
    "audio/ui_click.wav",           // SFX_UI_CLICK
    "audio/ui_menu.wav",            // SFX_UI_MENU
    "audio/music_menu.wav",         // MUS_MENU
    "audio/music_chase.wav",        // MUS_CHASE
    "audio/pickup.wav",             // SFX_PICKUP
    "audio/locker.wav",             // SFX_LOCKER
    "audio/heartbeat.wav",          // SFX_HEARTBEAT
    "audio/amb_creak.wav",          // SFX_AMB_CREAK
    "audio/amb_drip.wav",           // SFX_AMB_DRIP
};
static constexpr int kSampleRate = 22050;

static bool isLoopId(SoundID id) {
    return id == SoundID::AMB_SCHOOL_NIGHT || id == SoundID::AMB_UNDERGROUND ||
           id == SoundID::MUS_MENU || id == SoundID::MUS_CHASE;
}
static int loopChannel(SoundID id) { return (id == SoundID::MUS_MENU || id == SoundID::MUS_CHASE) ? 1 : 0; }

bool AudioManager::parseWav(const std::vector<uint8_t>& b, std::vector<int16_t>& out) {
    auto u16 = [&](size_t o) { return (uint32_t)b[o] | ((uint32_t)b[o + 1] << 8); };
    auto u32 = [&](size_t o) { return u16(o) | (u16(o + 2) << 16); };
    if (b.size() < 44 || std::memcmp(b.data(), "RIFF", 4) || std::memcmp(b.data() + 8, "WAVE", 4)) return false;
    size_t p = 12; bool fmtOk = false;
    while (p + 8 <= b.size()) {
        uint32_t sz = u32(p + 4);
        if (!std::memcmp(b.data() + p, "fmt ", 4) && p + 8 + 16 <= b.size()) {
            fmtOk = u16(p + 8) == 1 && u16(p + 10) == 1 && u32(p + 12) == (uint32_t)kSampleRate && u16(p + 22) == 16;
        } else if (!std::memcmp(b.data() + p, "data", 4)) {
            if (!fmtOk) return false;
            size_t n = std::min<size_t>(sz, b.size() - (p + 8)) / 2;
            if (n == 0) return false;
            out.resize(n);
            std::memcpy(out.data(), b.data() + p + 8, n * 2);   // little-endian host (all Android ABIs)
            return true;
        }
        p += 8 + sz + (sz & 1);
    }
    return false;
}

void AudioManager::loadClips() {
    int ok = 0, missing = 0; size_t bytes = 0;
    for (int i = 0; i < (int)SoundID::COUNT; ++i) {
        std::vector<uint8_t> raw;
        m_clips[i].clear();
        if (AssetManager::get().readBinary(kClipFile[i], raw) && parseWav(raw, m_clips[i])) {
            ++ok; bytes += m_clips[i].size() * 2;
        } else { m_clips[i].clear(); ++missing; }
    }
    LOGI("Audio clips: %d loaded (%zu KB), %d missing (tone/silence fallback)", ok, bytes / 1024, missing);
}

bool AudioManager::hasClip(SoundID id) const {
    int i = (int)id; return i >= 0 && i < (int)SoundID::COUNT && !m_clips[i].empty();
}

bool AudioManager::isPlaying(SoundID id) const {
    if (!isLoopId(id)) return false;
    const LoopVoice& v = m_loops[loopChannel(id)];
    return v.active.load() && v.id == (int)id;
}

void AudioManager::playSound(SoundID id, float volume, bool /*loop*/) {
    if (!m_initialized) return;
    const int idx = (int)id;
    if (idx < 0 || idx >= (int)SoundID::COUNT) return;

    if (isLoopId(id)) {
        LoopVoice& v = m_loops[loopChannel(id)];
        if (m_clips[idx].empty()) return;                       // optional asset missing -> silent
        const float g = volume * (loopChannel(id) == 1 ? m_musicVol : m_sfxVol);
        if (v.active.load() && v.id == idx) { if (std::fabs(v.gain - g) > 0.001f) setLoopVolume(v, g); return; }
        if (!v.obj && !createLoopVoice(v)) { LOGW("audio loop voice creation failed"); return; }
        v.active.store(false);
        (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_STOPPED);
        (*v.bq)->Clear(v.bq);
        v.data = m_clips[idx].data(); v.bytes = (uint32_t)(m_clips[idx].size() * sizeof(int16_t)); v.id = idx;
        setLoopVolume(v, g);
        v.active.store(true);
        (*v.bq)->Enqueue(v.bq, v.data, v.bytes);
        if (!m_suspended) (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_PLAYING);
        return;
    }

    const std::vector<int16_t>& clip = m_clips[idx];
    if (clip.empty()) {
        // Genuinely optional asset missing: short synthesised tone so the event is still audible.
        static const float FREQ_MAP[] = {
            55.0f, 40.0f, 300.0f, 200.0f, 180.0f, 880.0f, 120.0f, 200.0f, 150.0f, 440.0f, 280.0f,
            320.0f, 880.0f, 220.0f, 660.0f, 110.0f, 700.0f, 500.0f, 600.0f, 440.0f, 330.0f,
            0.0f, 0.0f, 740.0f, 160.0f, 0.0f, 0.0f, 0.0f
        };
        if (idx < (int)(sizeof(FREQ_MAP) / sizeof(float)) && FREQ_MAP[idx] > 0.0f)
            playTone(FREQ_MAP[idx], 0.12f, volume * m_sfxVol);
        return;
    }
    Voice* voice = nullptr;
    for (Voice& v : m_voices) {
        if (!v.obj) { if (!createVoice(v)) { LOGW("audio voice creation failed"); return; } voice = &v; break; }
        SLAndroidSimpleBufferQueueState st = {};
        if ((*v.bq)->GetState(v.bq, &st) == SL_RESULT_SUCCESS && st.count == 0) { voice = &v; break; }
    }
    if (!voice) return;                                         // all voices busy: drop (never blocks)
    const float g = std::max(0.0f, std::min(1.0f, volume * m_sfxVol));
    voice->pcm.resize(clip.size());
    for (size_t i = 0; i < clip.size(); ++i) voice->pcm[i] = (int16_t)((float)clip[i] * g);
    (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_PLAYING);
    (*voice->bq)->Enqueue(voice->bq, voice->pcm.data(), (SLuint32)(voice->pcm.size() * sizeof(int16_t)));
}

void AudioManager::stopSound(SoundID id) {
    if (!m_initialized || !isLoopId(id)) return;
    LoopVoice& v = m_loops[loopChannel(id)];
    if (!v.obj || v.id != (int)id) return;
    v.active.store(false); v.id = -1;
    (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_STOPPED);
    (*v.bq)->Clear(v.bq);
}

void AudioManager::stopAll() {
    if (!m_initialized) return;
    for (LoopVoice& v : m_loops) {
        if (!v.obj) continue;
        v.active.store(false); v.id = -1;
        (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_STOPPED);
        (*v.bq)->Clear(v.bq);
    }
    for (Voice& v : m_voices) if (v.obj) { (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_STOPPED); (*v.bq)->Clear(v.bq); }
}

void AudioManager::setSuspended(bool s) {
    if (!m_initialized || s == m_suspended) return;
    m_suspended = s;
    for (LoopVoice& v : m_loops)
        if (v.obj && v.active.load()) (*v.play)->SetPlayState(v.play, s ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
    for (Voice& v : m_voices)
        if (v.obj && s) (*v.play)->SetPlayState(v.play, SL_PLAYSTATE_PAUSED);
}

void AudioManager::setMusicVolume(float v) { m_musicVol = v; if (m_loops[1].obj && m_loops[1].active.load()) setLoopVolume(m_loops[1], m_loops[1].gain); }
void AudioManager::setSFXVolume  (float v) { m_sfxVol   = v; }

void AudioManager::setLoopVolume(LoopVoice& v, float gain) {
    v.gain = gain;
    if (!v.vol) return;
    float g = std::max(0.0001f, std::min(1.0f, gain));
    SLmillibel mb = (SLmillibel)(2000.0f * std::log10(g));
    SLmillibel lo = SL_MILLIBEL_MIN;
    if (mb < lo) mb = lo;
    (*v.vol)->SetVolumeLevel(v.vol, mb);
}

void AudioManager::loopCallback(SLAndroidSimpleBufferQueueItf bq, void* ctx) {
    LoopVoice* v = static_cast<LoopVoice*>(ctx);
    if (v->active.load() && v->data) (*bq)->Enqueue(bq, v->data, v->bytes);   // seamless restart
}

bool AudioManager::createLoopVoice(LoopVoice& v) {
    SLDataLocator_AndroidSimpleBufferQueue bqLoc = { SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2 };
    SLDataFormat_PCM fmt = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource audioSrc = {&bqLoc, &fmt};
    SLDataLocator_OutputMix outLoc = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink audioSnk = {&outLoc, nullptr};
    const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_VOLUME};
    const SLboolean     req[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};      // volume is optional
    if ((*m_engine)->CreateAudioPlayer(m_engine, &v.obj, &audioSrc, &audioSnk, 2, ids, req) != SL_RESULT_SUCCESS) { v.obj = nullptr; return false; }
    if ((*v.obj)->Realize(v.obj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
        (*v.obj)->GetInterface(v.obj, SL_IID_PLAY, &v.play) != SL_RESULT_SUCCESS ||
        (*v.obj)->GetInterface(v.obj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &v.bq) != SL_RESULT_SUCCESS) {
        (*v.obj)->Destroy(v.obj); v.obj = nullptr; v.play = nullptr; v.bq = nullptr; return false;
    }
    if ((*v.obj)->GetInterface(v.obj, SL_IID_VOLUME, &v.vol) != SL_RESULT_SUCCESS) v.vol = nullptr;
    (*v.bq)->RegisterCallback(v.bq, &AudioManager::loopCallback, &v);
    return true;
}

bool AudioManager::createVoice(Voice& v) {
    SLDataLocator_AndroidSimpleBufferQueue bqLoc = { SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 1 };
    SLDataFormat_PCM fmt = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource audioSrc = {&bqLoc, &fmt};
    SLDataLocator_OutputMix outLoc = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink audioSnk = {&outLoc, nullptr};
    // Android only implements the *simple* buffer queue for audio players.
    const SLInterfaceID ids[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE};
    const SLboolean     req[] = {SL_BOOLEAN_TRUE};
    if ((*m_engine)->CreateAudioPlayer(m_engine, &v.obj, &audioSrc, &audioSnk, 1, ids, req)
            != SL_RESULT_SUCCESS) { v.obj = nullptr; return false; }
    if ((*v.obj)->Realize(v.obj, SL_BOOLEAN_FALSE) != SL_RESULT_SUCCESS ||
        (*v.obj)->GetInterface(v.obj, SL_IID_PLAY, &v.play) != SL_RESULT_SUCCESS ||
        (*v.obj)->GetInterface(v.obj, SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &v.bq) != SL_RESULT_SUCCESS) {
        (*v.obj)->Destroy(v.obj); v = Voice(); return false;
    }
    return true;
}

void AudioManager::playTone(float freqHz, float durationSec, float vol) {
    if (!m_initialized || !m_engine) return;

    // Find a free voice (created lazily); drop the sound if all are busy.
    Voice* voice = nullptr;
    for (Voice& v : m_voices) {
        if (!v.obj) { if (!createVoice(v)) { LOGW("audio voice creation failed"); return; } voice = &v; break; }
        SLAndroidSimpleBufferQueueState st = {};
        if ((*v.bq)->GetState(v.bq, &st) == SL_RESULT_SUCCESS && st.count == 0) { voice = &v; break; }
    }
    if (!voice) return;

    const int SAMPLE_RATE = kSampleRate;
    const int numSamples  = (int)(SAMPLE_RATE * durationSec);
    if (numSamples <= 0) return;
    voice->pcm.resize((size_t)numSamples);
    for (int i = 0; i < numSamples; ++i) {
        float t   = (float)i / SAMPLE_RATE;
        float env = (t < 0.01f) ? t/0.01f
                  : (t > durationSec-0.01f) ? (durationSec-t)/0.01f : 1.0f;
        voice->pcm[(size_t)i] = (int16_t)(std::sin(2.0f * 3.14159f * freqHz * t) * 32767.0f * vol * env);
    }
    (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_PLAYING);
    (*voice->bq)->Enqueue(voice->bq, voice->pcm.data(), (SLuint32)(numSamples * sizeof(int16_t)));
}

} // namespace TheWarden
