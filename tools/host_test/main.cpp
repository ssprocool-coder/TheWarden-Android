#include "Engine.h"
#include <unistd.h>
#include <cstdio>
#include "AssetManager.h"
using namespace TheWarden;
#include <cstdlib>
int main(){ AssetManager::get().setHostDir(getenv("WARDEN_ASSETS")?getenv("WARDEN_ASSETS"):"../../assets"); Engine& e=Engine::getInstance(); EngineConfig c; e.start(c); static ANativeWindow w{1080,1920};
 e.setWindow(&w,1080,1920); sleep(3); printf("lastError='%s' phase=%d\n", e.getLastError().c_str(), (int)e.getPhase());
 e.onTouchDown(0,540,900); usleep(100000); e.onTouchUp(0,540,900); sleep(1); for(int i=0;i<12;i++){ e.onTouchDown(0,540,1600); usleep(60000); e.onTouchUp(0,540,1600); usleep(400000);} sleep(getenv("WARDEN_TP")?14:8); printf("after tap phase=%d err='%s'\n",(int)e.getPhase(), e.getLastError().c_str()); e.stop(); return 0;}
