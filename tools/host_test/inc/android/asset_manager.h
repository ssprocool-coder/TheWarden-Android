#pragma once
#include <cstddef>
struct AAssetManager; struct AAsset; struct AAssetDir;
enum { AASSET_MODE_UNKNOWN=0, AASSET_MODE_BUFFER=3 };
inline AAsset* AAssetManager_open(AAssetManager*,const char*,int){return nullptr;}
inline long AAsset_getLength(AAsset*){return 0;}
inline int AAsset_read(AAsset*,void*,size_t){return 0;}
inline void AAsset_close(AAsset*){}
inline AAssetDir* AAssetManager_openDir(AAssetManager*,const char*){return nullptr;}
inline const char* AAssetDir_getNextFileName(AAssetDir*){return nullptr;}
inline void AAssetDir_close(AAssetDir*){}
