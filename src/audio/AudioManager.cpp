#include "AudioManager.h"
#include "AssetManager.h"
#include "Logger.h"
#include <algorithm>
#include <cmath>
#include <cstring>

namespace TheWarden {
namespace {

constexpr int kSampleRate = 22050;
constexpr const char* kClipFiles[static_cast<size_t>(SoundID::COUNT)] = {
    "audio/amb_school_night.wav",
    "audio/amb_underground.wav",
    "audio/footstep_wood.wav",
    "audio/footstep_concrete.wav",
    "audio/granny_walk.wav",
    "audio/granny_alert.wav",
    "audio/bat_swing.wav",
    "audio/player_hit.wav",
    "audio/player_faint.wav",
    "audio/door_open.wav",
    "audio/door_locked.wav",
    "audio/door_creak.wav",
    "audio/puzzle_success.wav",
    "audio/puzzle_fail.wav",
    "audio/switch_click.wav",
    "audio/generator_start.wav",
    "audio/police_siren.wav",
    "audio/student_cry.wav",
    "audio/reunion.wav",
    "audio/ui_click.wav",
    "audio/ui_menu.wav",
    "audio/music_menu.wav",
    "audio/music_chase.wav",
    "audio/pickup.wav",
    "audio/locker.wav",
    "audio/heartbeat.wav",
    "audio/amb_creak.wav",
    "audio/amb_drip.wav"
};

float clampVolume(float value) {
    return std::max(0.0f, std::min(1.0f, value));
}

} // namespace

AudioManager& AudioManager::get() {
    static AudioManager instance;
    return instance;
}

bool AudioManager::init() {
    if (m_initialized) return true;

    SLresult result = slCreateEngine(&m_engineObj, 0, nullptr, 0, nullptr, nullptr);
    if (result != SL_RESULT_SUCCESS) {
        LOGE("OpenSL engine create failed (%d)", result);
        return false;
    }
    result = (*m_engineObj)->Realize(m_engineObj, SL_BOOLEAN_FALSE);
    if (result != SL_RESULT_SUCCESS) {
        LOGE("OpenSL engine realize failed (%d)", result);
        shutdown();
        return false;
    }
    result = (*m_engineObj)->GetInterface(m_engineObj, SL_IID_ENGINE, &m_engine);
    if (result != SL_RESULT_SUCCESS) {
        LOGE("OpenSL engine interface failed (%d)", result);
        shutdown();
        return false;
    }
    result = (*m_engine)->CreateOutputMix(m_engine, &m_outputMix, 0, nullptr, nullptr);
    if (result != SL_RESULT_SUCCESS) {
        LOGE("OpenSL output mix create failed (%d)", result);
        shutdown();
        return false;
    }
    result = (*m_outputMix)->Realize(m_outputMix, SL_BOOLEAN_FALSE);
    if (result != SL_RESULT_SUCCESS) {
        LOGE("OpenSL output mix realize failed (%d)", result);
        shutdown();
        return false;
    }

    m_initialized = true;
    loadClips();
    LOGI("AudioManager initialized; loading %d bundled PCM clips",
         static_cast<int>(SoundID::COUNT));
    return true;
}

void AudioManager::shutdown() {
    for (LoopVoice& voice : m_loops) {
        voice.active.store(false);
        if (voice.play) (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
        if (voice.queue) (*voice.queue)->Clear(voice.queue);
        if (voice.object) (*voice.object)->Destroy(voice.object);
        voice.object = nullptr;
        voice.play = nullptr;
        voice.queue = nullptr;
        voice.volume = nullptr;
        voice.data = nullptr;
        voice.byteCount = 0;
        voice.soundId = -1;
    }
    for (Voice& voice : m_voices) {
        if (voice.play) (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
        if (voice.queue) (*voice.queue)->Clear(voice.queue);
        if (voice.object) (*voice.object)->Destroy(voice.object);
        voice = Voice();
    }
    if (m_outputMix) {
        (*m_outputMix)->Destroy(m_outputMix);
        m_outputMix = nullptr;
    }
    if (m_engineObj) {
        (*m_engineObj)->Destroy(m_engineObj);
        m_engineObj = nullptr;
    }
    m_engine = nullptr;
    m_initialized = false;
    m_suspended = false;
    for (auto& clip : m_clips) clip.clear();
}

void AudioManager::loadClips() {
    int loaded = 0;
    size_t pcmBytes = 0;
    for (size_t i = 0; i < m_clips.size(); ++i) {
        std::vector<uint8_t> wav;
        std::vector<int16_t>& pcm = m_clips[i];
        pcm.clear();
        if (AssetManager::get().readBinary(kClipFiles[i], wav) && parseWav(wav, pcm)) {
            ++loaded;
            pcmBytes += pcm.size() * sizeof(int16_t);
        } else {
            pcm.clear();
            LOGW("Audio clip unavailable or invalid: %s", kClipFiles[i]);
        }
    }
    LOGI("Audio assets loaded: %d/%d clips (%zu KiB PCM)",
         loaded, static_cast<int>(m_clips.size()), pcmBytes / 1024);
}

bool AudioManager::parseWav(const std::vector<uint8_t>& bytes,
                            std::vector<int16_t>& pcm) const {
    if (bytes.size() < 12 || std::memcmp(bytes.data(), "RIFF", 4) != 0 ||
        std::memcmp(bytes.data() + 8, "WAVE", 4) != 0) return false;

    auto read16 = [&](size_t offset) -> uint16_t {
        return static_cast<uint16_t>(bytes[offset]) |
               static_cast<uint16_t>(bytes[offset + 1] << 8);
    };
    auto read32 = [&](size_t offset) -> uint32_t {
        return static_cast<uint32_t>(bytes[offset]) |
               (static_cast<uint32_t>(bytes[offset + 1]) << 8) |
               (static_cast<uint32_t>(bytes[offset + 2]) << 16) |
               (static_cast<uint32_t>(bytes[offset + 3]) << 24);
    };

    bool formatValid = false;
    size_t offset = 12;
    while (offset <= bytes.size() && bytes.size() - offset >= 8) {
        const uint32_t chunkSize = read32(offset + 4);
        const size_t payload = offset + 8;
        if (chunkSize > bytes.size() - payload) return false;

        if (std::memcmp(bytes.data() + offset, "fmt ", 4) == 0) {
            if (chunkSize < 16) return false;
            formatValid = read16(payload) == 1 &&
                          read16(payload + 2) == 1 &&
                          read32(payload + 4) == kSampleRate &&
                          read16(payload + 14) == 16;
        } else if (std::memcmp(bytes.data() + offset, "data", 4) == 0) {
            if (!formatValid || chunkSize < 2 || chunkSize % 2 != 0) return false;
            pcm.resize(chunkSize / sizeof(int16_t));
            for (size_t i = 0; i < pcm.size(); ++i)
                pcm[i] = static_cast<int16_t>(read16(payload + i * sizeof(int16_t)));
            return !pcm.empty();
        }
        offset = payload + chunkSize + (chunkSize & 1u);
    }
    return false;
}

bool AudioManager::hasClip(SoundID id) const {
    const int index = static_cast<int>(id);
    return index >= 0 && index < static_cast<int>(m_clips.size()) &&
           !m_clips[static_cast<size_t>(index)].empty();
}

bool AudioManager::isLoopId(SoundID id) {
    return id == SoundID::AMB_SCHOOL_NIGHT || id == SoundID::AMB_UNDERGROUND ||
           id == SoundID::MUS_MENU || id == SoundID::MUS_CHASE;
}

int AudioManager::loopChannel(SoundID id) {
    return (id == SoundID::MUS_MENU || id == SoundID::MUS_CHASE) ? 1 : 0;
}

bool AudioManager::isPlaying(SoundID id) const {
    if (!isLoopId(id)) return false;
    const LoopVoice& voice = m_loops[loopChannel(id)];
    return voice.active.load() && voice.soundId == static_cast<int>(id);
}

bool AudioManager::createVoice(Voice& voice) {
    SLDataLocator_AndroidSimpleBufferQueue queueLocator = {
        SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 1
    };
    SLDataFormat_PCM format = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource source = {&queueLocator, &format};
    SLDataLocator_OutputMix outputLocator = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink sink = {&outputLocator, nullptr};
    const SLInterfaceID interfaces[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_VOLUME};
    const SLboolean required[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};
    SLresult result = (*m_engine)->CreateAudioPlayer(m_engine, &voice.object, &source,
                                                      &sink, 2, interfaces, required);
    if (result != SL_RESULT_SUCCESS || !voice.object) {
        voice.object = nullptr;
        return false;
    }
    result = (*voice.object)->Realize(voice.object, SL_BOOLEAN_FALSE);
    if (result == SL_RESULT_SUCCESS)
        result = (*voice.object)->GetInterface(voice.object, SL_IID_PLAY, &voice.play);
    if (result == SL_RESULT_SUCCESS)
        result = (*voice.object)->GetInterface(voice.object,
                                              SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &voice.queue);
    if (result != SL_RESULT_SUCCESS) {
        (*voice.object)->Destroy(voice.object);
        voice.object = nullptr;
        voice.play = nullptr;
        voice.queue = nullptr;
        return false;
    }
    if ((*voice.object)->GetInterface(voice.object, SL_IID_VOLUME, &voice.volume) != SL_RESULT_SUCCESS)
        voice.volume = nullptr;
    return true;
}

bool AudioManager::createLoopVoice(LoopVoice& voice) {
    SLDataLocator_AndroidSimpleBufferQueue queueLocator = {
        SL_DATALOCATOR_ANDROIDSIMPLEBUFFERQUEUE, 2
    };
    SLDataFormat_PCM format = {
        SL_DATAFORMAT_PCM, 1, SL_SAMPLINGRATE_22_05,
        SL_PCMSAMPLEFORMAT_FIXED_16, SL_PCMSAMPLEFORMAT_FIXED_16,
        SL_SPEAKER_FRONT_CENTER, SL_BYTEORDER_LITTLEENDIAN
    };
    SLDataSource source = {&queueLocator, &format};
    SLDataLocator_OutputMix outputLocator = {SL_DATALOCATOR_OUTPUTMIX, m_outputMix};
    SLDataSink sink = {&outputLocator, nullptr};
    const SLInterfaceID interfaces[] = {SL_IID_ANDROIDSIMPLEBUFFERQUEUE, SL_IID_VOLUME};
    const SLboolean required[] = {SL_BOOLEAN_TRUE, SL_BOOLEAN_FALSE};
    SLresult result = (*m_engine)->CreateAudioPlayer(m_engine, &voice.object, &source,
                                                      &sink, 2, interfaces, required);
    if (result != SL_RESULT_SUCCESS || !voice.object) {
        voice.object = nullptr;
        return false;
    }
    result = (*voice.object)->Realize(voice.object, SL_BOOLEAN_FALSE);
    if (result == SL_RESULT_SUCCESS)
        result = (*voice.object)->GetInterface(voice.object, SL_IID_PLAY, &voice.play);
    if (result == SL_RESULT_SUCCESS)
        result = (*voice.object)->GetInterface(voice.object,
                                              SL_IID_ANDROIDSIMPLEBUFFERQUEUE, &voice.queue);
    if (result != SL_RESULT_SUCCESS) {
        (*voice.object)->Destroy(voice.object);
        voice.object = nullptr;
        voice.play = nullptr;
        voice.queue = nullptr;
        return false;
    }
    if ((*voice.object)->GetInterface(voice.object, SL_IID_VOLUME, &voice.volume) != SL_RESULT_SUCCESS)
        voice.volume = nullptr;
    (*voice.queue)->RegisterCallback(voice.queue, &AudioManager::loopCallback, &voice);
    return true;
}

void AudioManager::loopCallback(SLAndroidSimpleBufferQueueItf queue, void* context) {
    auto* voice = static_cast<LoopVoice*>(context);
    if (voice->active.load() && voice->data && voice->byteCount)
        (*queue)->Enqueue(queue, voice->data, voice->byteCount);
}

void AudioManager::setLoopVolume(LoopVoice& voice, float gain) {
    voice.gain = clampVolume(gain);
    if (!voice.volume) return;
    const SLmillibel level = voice.gain > 0.0001f
        ? static_cast<SLmillibel>(2000.0f * std::log10(voice.gain))
        : SL_MILLIBEL_MIN;
    (*voice.volume)->SetVolumeLevel(voice.volume, std::max<SLmillibel>(SL_MILLIBEL_MIN, level));
}

void AudioManager::playLoop(SoundID id, float volume) {
    if (!hasClip(id)) return;
    LoopVoice& voice = m_loops[loopChannel(id)];
    const int idValue = static_cast<int>(id);
    const float gain = clampVolume(volume * (loopChannel(id) == 1 ? m_musicVol : m_sfxVol));
    if (voice.active.load() && voice.soundId == idValue) {
        if (std::fabs(voice.gain - gain) > 0.001f) setLoopVolume(voice, gain);
        return;
    }
    if (!voice.object && !createLoopVoice(voice)) {
        LOGW("Unable to create OpenSL loop voice for sound %d", idValue);
        return;
    }

    voice.active.store(false);
    (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
    (*voice.queue)->Clear(voice.queue);
    voice.data = m_clips[static_cast<size_t>(id)].data();
    voice.byteCount = static_cast<SLuint32>(m_clips[static_cast<size_t>(id)].size() * sizeof(int16_t));
    voice.soundId = idValue;
    setLoopVolume(voice, gain);
    if ((*voice.queue)->Enqueue(voice.queue, voice.data, voice.byteCount) != SL_RESULT_SUCCESS) {
        voice.soundId = -1;
        voice.data = nullptr;
        voice.byteCount = 0;
        LOGW("Unable to queue OpenSL loop sound %d", idValue);
        return;
    }
    voice.active.store(true);
    if (!m_suspended) (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_PLAYING);
}

void AudioManager::playSound(SoundID id, float volume, bool loop) {
    if (!m_initialized) return;
    const int index = static_cast<int>(id);
    if (index < 0 || index >= static_cast<int>(SoundID::COUNT)) return;
    if (loop || isLoopId(id)) {
        playLoop(id, volume);
        return;
    }

    Voice* voice = nullptr;
    for (Voice& candidate : m_voices) {
        if (!candidate.object) {
            if (!createVoice(candidate)) continue;
            voice = &candidate;
            break;
        }
        SLAndroidSimpleBufferQueueState state = {};
        if ((*candidate.queue)->GetState(candidate.queue, &state) == SL_RESULT_SUCCESS &&
            state.count == 0) {
            voice = &candidate;
            break;
        }
    }
    if (!voice) {
        LOGW("All OpenSL one-shot voices busy; dropping sound %d", index);
        return;
    }

    voice->toneBuffer.clear();
    const std::vector<int16_t>& clip = m_clips[static_cast<size_t>(id)];
    const int16_t* data = nullptr;
    size_t sampleCount = 0;
    if (!clip.empty()) {
        data = clip.data();
        sampleCount = clip.size();
    } else {
        static const float frequencies[] = {
            55, 40, 300, 200, 180, 880, 120, 200, 150, 440, 280, 320, 880, 220,
            660, 110, 700, 500, 600, 440, 330, 0, 0, 740, 160, 0, 0, 0
        };
        if (frequencies[index] <= 0.0f) return;
        const float duration = 0.12f;
        sampleCount = static_cast<size_t>(kSampleRate * duration);
        voice->toneBuffer.resize(sampleCount);
        const float gain = clampVolume(volume * m_sfxVol);
        for (size_t i = 0; i < sampleCount; ++i) {
            const float time = static_cast<float>(i) / kSampleRate;
            const float envelope = std::min(1.0f, std::min(time / 0.01f, (duration - time) / 0.01f));
            voice->toneBuffer[i] = static_cast<int16_t>(
                std::sin(6.28318530718f * frequencies[index] * time) * 32767.0f * gain * envelope);
        }
        data = voice->toneBuffer.data();
    }

    if (!data || sampleCount == 0) return;
    (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_STOPPED);
    (*voice->queue)->Clear(voice->queue);
    voice->data = data;
    voice->byteCount = static_cast<SLuint32>(sampleCount * sizeof(int16_t));
    voice->soundId = index;
    if (voice->volume && !clip.empty()) {
        const float gain = clampVolume(volume * m_sfxVol);
        const SLmillibel level = gain > 0.0001f
            ? static_cast<SLmillibel>(2000.0f * std::log10(gain))
            : SL_MILLIBEL_MIN;
        (*voice->volume)->SetVolumeLevel(voice->volume,
                                         std::max<SLmillibel>(SL_MILLIBEL_MIN, level));
    }
    if ((*voice->queue)->Enqueue(voice->queue, data, voice->byteCount) != SL_RESULT_SUCCESS) {
        voice->data = nullptr;
        voice->byteCount = 0;
        LOGW("Unable to queue OpenSL sound %d", index);
        return;
    }
    if (!m_suspended) (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_PLAYING);
}

void AudioManager::stopSound(SoundID id) {
    if (!m_initialized) return;
    if (isLoopId(id)) {
        LoopVoice& voice = m_loops[loopChannel(id)];
        if (voice.soundId == static_cast<int>(id) && voice.object) {
            voice.active.store(false);
            (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
            (*voice.queue)->Clear(voice.queue);
            voice.soundId = -1;
            voice.data = nullptr;
            voice.byteCount = 0;
        }
    }
    for (Voice& voice : m_voices) {
        if (voice.object && voice.soundId == static_cast<int>(id)) {
            (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
            (*voice.queue)->Clear(voice.queue);
            voice.data = nullptr;
            voice.byteCount = 0;
            voice.soundId = -1;
            voice.toneBuffer.clear();
        }
    }
}

void AudioManager::stopAll() {
    if (!m_initialized) return;
    for (LoopVoice& voice : m_loops) {
        if (!voice.object) continue;
        voice.active.store(false);
        (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
        (*voice.queue)->Clear(voice.queue);
        voice.soundId = -1;
        voice.data = nullptr;
        voice.byteCount = 0;
    }
    for (Voice& voice : m_voices) {
        if (!voice.object) continue;
        (*voice.play)->SetPlayState(voice.play, SL_PLAYSTATE_STOPPED);
        (*voice.queue)->Clear(voice.queue);
        voice.soundId = -1;
        voice.data = nullptr;
        voice.byteCount = 0;
        voice.toneBuffer.clear();
    }
}

void AudioManager::setSuspended(bool suspended) {
    if (!m_initialized || suspended == m_suspended) return;
    m_suspended = suspended;
    for (LoopVoice& voice : m_loops) {
        if (voice.object && voice.active.load())
            (*voice.play)->SetPlayState(voice.play,
                                        suspended ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
    }
    for (Voice& voice : m_voices) {
        if (voice.object && voice.byteCount)
            (*voice.play)->SetPlayState(voice.play,
                                        suspended ? SL_PLAYSTATE_PAUSED : SL_PLAYSTATE_PLAYING);
    }
}

void AudioManager::setMusicVolume(float volume) {
    m_musicVol = clampVolume(volume);
    for (LoopVoice& voice : m_loops) {
        if (voice.active.load() && (voice.soundId == static_cast<int>(SoundID::MUS_MENU) ||
                                    voice.soundId == static_cast<int>(SoundID::MUS_CHASE)))
            setLoopVolume(voice, m_musicVol);
    }
}

void AudioManager::setSFXVolume(float volume) {
    m_sfxVol = clampVolume(volume);
}

void AudioManager::playTone(float frequency, float duration, float volume) {
    if (!m_initialized || frequency <= 0.0f || duration <= 0.0f) return;
    const int index = static_cast<int>(SoundID::SFX_UI_CLICK);
    Voice* voice = nullptr;
    for (Voice& candidate : m_voices) {
        if (!candidate.object && createVoice(candidate)) { voice = &candidate; break; }
        if (candidate.object) {
            SLAndroidSimpleBufferQueueState state = {};
            if ((*candidate.queue)->GetState(candidate.queue, &state) == SL_RESULT_SUCCESS &&
                state.count == 0) { voice = &candidate; break; }
        }
    }
    if (!voice) return;

    const size_t sampleCount = static_cast<size_t>(std::min(duration, 2.0f) * kSampleRate);
    voice->toneBuffer.resize(sampleCount);
    const float gain = clampVolume(volume * m_sfxVol);
    for (size_t i = 0; i < sampleCount; ++i) {
        const float time = static_cast<float>(i) / kSampleRate;
        const float envelope = std::min(1.0f, std::min(time / 0.01f, (duration - time) / 0.01f));
        voice->toneBuffer[i] = static_cast<int16_t>(
            std::sin(6.28318530718f * frequency * time) * 32767.0f * gain * envelope);
    }
    (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_STOPPED);
    (*voice->queue)->Clear(voice->queue);
    voice->data = voice->toneBuffer.data();
    voice->byteCount = static_cast<SLuint32>(voice->toneBuffer.size() * sizeof(int16_t));
    voice->soundId = index;
    if ((*voice->queue)->Enqueue(voice->queue, voice->data, voice->byteCount) == SL_RESULT_SUCCESS &&
        !m_suspended)
        (*voice->play)->SetPlayState(voice->play, SL_PLAYSTATE_PLAYING);
}

} // namespace TheWarden
