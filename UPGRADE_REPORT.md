# THE WARDEN - Upgrade Report

**Build status: NO APK WAS BUILT.** The work environment cannot reach the Android SDK / NDK / Gradle download hosts
(dl.google.com, maven.google.com, services.gradle.org). Everything below was verified on a desktop OpenGL ES 3.2
stand-in (Mesa llvmpipe) with Android API stubs. Nothing has been run on a real Android device or emulator.
Build with the CI workflow or `cd android && ./gradlew assembleDebug` (JDK 17).

## Inspection findings (main project = TheWarden_Assets_Integrated.zip)
* The uploaded debug APK was built from an OLDER revision (Java render thread, `nativeInit/nativeStep`), not from this source
  (native render thread, `nativeStart/nativeSurfaceChanged`). It was used for reference only.
* The source already had: 82 imported assets (textures/models/audio), ResourceCache, props, lamps, flashlight view-model,
  Granny model with walk/bat animation, audio director, 15 puzzles, 10 students, chapters 1-8.
* Real problems found: portrait-only UI and input; **camera look never worked** (InputManager cleared the swipe before the
  player read it); no jump; props had no collision; no settings screen; inventory items could not be used; Granny noticed the
  player instantly, could not get unstuck, ignored whether she saw you hide; dialogue tap-reveal bug; no word wrap.

## Implemented and tested (host tests; see tools/host_test/e2e)
| Area | What changed | Evidence |
|---|---|---|
| Landscape | Manifest `sensorLandscape`; whole 2D UI rewritten in resolution-independent UI units (720 units tall); puzzle screens fitted/letterboxed | 1920x1080 screenshots of every screen |
| Controls | Floating stick (left), look-swipe (right), USE/JUMP/RUN/DUCK/BAG/PAUSE buttons from one layout used for drawing and hit-testing; short taps latched; touches released on pause | scripted touch test: view changes after stick and after swipe |
| Camera rotation | Fixed look-input bug; sensitivity + invert setting | swipe test |
| Movement | Walk, run, **jump** (arc, loud landing), **crouch toggle**, head bob; feet-based collision | jump clears all 8 low props tested |
| Collision | 177 furniture colliders + walls + doors; doorways kept clear; stairwell doorway bug fixed | all 52 interactables and 38 doorways reachable (flood fill) |
| Granny AI | Detection meter (closer = faster), ALERT pause before chase, investigate with scanning, hears sounds (muffled through walls), loses sight -> searches last known position, stuck detection, **drags you out of a locker if she saw you hide** | 5 scripted scenarios all as designed; 10-min patrol sim without stalls |
| Story | Intro cutscene, wake-up cutscene, Granny-reveal cutscene, ending cutscene with police lights, SKIP button; 6 lore pages (environmental storytelling); victory epilogue + time | story chain 1->5 verified in the e2e log |
| UI | Main menu, **Settings** (music, SFX, look speed, invert, graphics LOW/MED/HIGH, vibration; saved), pause menu (+settings), **inventory with USE/READ/TOGGLE** (flashlight on/off, re-read notes), game over with CONTINUE/MAIN MENU, wrapped dialogue + SKIP | screenshots + touch test |
| Performance | Quality presets (draw/prop distance, flashlight cone, shadows, internal resolution via Java `setFixedSize`), frustum + distance culling, uniform/VP caching, blob shadows | ASAN/UBSan clean full run; real-device FPS NOT measured |
| Stability | Threading/EGL lifecycle from earlier rounds kept; ASAN+UBSan clean run of the whole landscape scenario | see above |

## Not done / limitations (honest list)
* **No APK, no device/emulator run, no Logcat, no real GPU (Mali/Adreno) or real audio test.**
* No new 3D models or character rigs were authored: Granny and the viewmodel use the imported models; the player has no body (first person).
* Shadows are soft blob shadows only (no real-time shadow maps); no dynamic windows/outdoor weather; fog and lighting are the existing system.
* Rendering scale for LOW/MEDIUM uses Android surface scaling (Java); untested on device.
* Settings "vibration" is stored but there is no haptics call yet. Music/ambience uses the existing audio director.
* The story still stalls nowhere in tests, but puzzles were not each solved by hand; balance (speeds, damage) untuned.
* Granny uses room/door routing, not a navmesh; very cluttered rooms may still slow her.
