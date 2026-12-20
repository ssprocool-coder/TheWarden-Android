#include <SLES/OpenSLES.h>
#include <SLES/OpenSLES_Android.h>
const SLInterfaceID SL_IID_ENGINE = (SLInterfaceID)1, SL_IID_PLAY = (SLInterfaceID)2, SL_IID_BUFFERQUEUE = (SLInterfaceID)3,
                    SL_IID_ANDROIDSIMPLEBUFFERQUEUE = (SLInterfaceID)4;
SLresult slCreateEngine(SLObjectItf*, SLuint32, const void*, SLuint32, const SLInterfaceID*, const SLboolean*) { return 1; /* no audio on host */ }
const SLInterfaceID SL_IID_VOLUME = (SLInterfaceID)5;
