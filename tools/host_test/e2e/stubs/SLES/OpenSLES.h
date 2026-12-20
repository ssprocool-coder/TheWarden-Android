#pragma once
#include <cstdint>
typedef uint32_t SLuint32; typedef int32_t SLint32; typedef uint32_t SLresult; typedef uint32_t SLboolean;
typedef uint16_t SLuint16; typedef uint32_t SLmillibel;
#define SL_RESULT_SUCCESS 0u
#define SL_BOOLEAN_TRUE 1u
#define SL_BOOLEAN_FALSE 0u
struct SLObjectItf_; typedef const SLObjectItf_* const* SLObjectItf;
struct SLEngineItf_; typedef const SLEngineItf_* const* SLEngineItf;
struct SLPlayItf_; typedef const SLPlayItf_* const* SLPlayItf;
typedef const void* SLInterfaceID;
struct SLObjectItf_ {
  SLresult (*Realize)(SLObjectItf, SLboolean);
  SLresult (*GetInterface)(SLObjectItf, SLInterfaceID, void*);
  void (*Destroy)(SLObjectItf);
};
struct SLEngineItf_ {
  SLresult (*CreateOutputMix)(SLEngineItf, SLObjectItf*, SLuint32, const SLInterfaceID*, const SLboolean*);
  SLresult (*CreateAudioPlayer)(SLEngineItf, SLObjectItf*, void*, void*, SLuint32, const SLInterfaceID*, const SLboolean*);
};
struct SLVolumeItf_; typedef const SLVolumeItf_* const* SLVolumeItf;
struct SLVolumeItf_ { SLresult (*SetVolumeLevel)(SLVolumeItf, SLmillibel); SLresult (*GetVolumeLevel)(SLVolumeItf, SLmillibel*); };
extern const SLInterfaceID SL_IID_VOLUME;
#define SL_MILLIBEL_MIN (-32768)
#define SL_PLAYSTATE_PAUSED 2u
struct SLPlayItf_ { SLresult (*SetPlayState)(SLPlayItf, SLuint32); SLresult (*GetPlayState)(SLPlayItf, SLuint32*); };
#define SL_PLAYSTATE_STOPPED 1u
#define SL_PLAYSTATE_PLAYING 3u
extern const SLInterfaceID SL_IID_ENGINE, SL_IID_PLAY, SL_IID_BUFFERQUEUE;
SLresult slCreateEngine(SLObjectItf*, SLuint32, const void*, SLuint32, const SLInterfaceID*, const SLboolean*);
#define SL_DATALOCATOR_OUTPUTMIX 4u
#define SL_DATAFORMAT_PCM 2u
#define SL_SAMPLINGRATE_44_1 44100000u
#define SL_PCMSAMPLEFORMAT_FIXED_16 16u
#define SL_SPEAKER_FRONT_CENTER 4u
#define SL_BYTEORDER_LITTLEENDIAN 2u
struct SLDataLocator_OutputMix { SLuint32 locatorType; SLObjectItf outputMix; };
struct SLDataFormat_PCM { SLuint32 formatType, numChannels, samplesPerSec, bitsPerSample, containerSize, channelMask, endianness; };
struct SLDataSource { void* pLocator; void* pFormat; };
struct SLDataSink { void* pLocator; void* pFormat; };
#define SL_SAMPLINGRATE_22_05 22050000u
