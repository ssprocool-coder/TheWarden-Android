#include "AudioManager.h"
namespace TheWarden {
AudioManager& AudioManager::get(){ static AudioManager a; return a; }
bool AudioManager::init(){return true;} void AudioManager::shutdown(){}
void AudioManager::playSound(SoundID,float,bool){} void AudioManager::stopSound(SoundID){} void AudioManager::stopAll(){}
void AudioManager::setMusicVolume(float){} void AudioManager::setSFXVolume(float){} void AudioManager::playTone(float,float,float){}
bool AudioManager::createVoice(Voice&){return true;}
bool AudioManager::isPlaying(SoundID) const {return false;} bool AudioManager::hasClip(SoundID) const {return false;} void AudioManager::setSuspended(bool){}
}
