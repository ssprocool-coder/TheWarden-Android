# The Warden — Android Studio build

## Open the project

Open the **`TheWarden/android`** folder in Android Studio (do not open the repository root as a Gradle project).

Android Studio should use:

- Gradle: 8.1.1
- Android Gradle Plugin: 8.1.1
- JDK: 17
- Android SDK Platform 33
- Android NDK 25.2.9519653
- CMake 3.22.1

Install the SDK/NDK/CMake versions above from **Tools → SDK Manager → SDK Tools** if Android Studio reports that they are missing.

## Build the APK

Choose **Build → Make Project**, then:

**Build → Build Bundle(s) / APK(s) → Build APK(s)**

The debug APK is generated at:

`app/build/outputs/apk/debug/app-debug.apk`

## Important

The project is configured for **arm64-v8a** only. This is intentional for the current native game build.

The `assets/` directory is also wired to the Android asset folder. Keep game assets in the repository's top-level `assets/` directory.

## Command-line build

From this directory:

```text
./gradlew assembleDebug
```

On Windows:

```text
gradlew.bat assembleDebug
```

The Gradle wrapper is included, so Android Studio can use the pinned Gradle version instead of relying on a system Gradle installation.
