# EVI as a plugin and an Android app

The same instrument as the firmware, on a computer (a VST3 plugin and an app) and on Android: the FM-1's panel and
screen, the presets, the voice and the effects. It is compiled from the firmware's own source, not emulated.

> **Early test version.** Nobody has played it with a wind controller yet.

## Using it

- Breath is CC2 and pitch bend is the TM pad, as on the FM-1. GLO twice opens Setup, which shows the MIDI coming in.
- Knobs turn with the mouse wheel, or by dragging up and down. MASTER is the volume (double click: back to 0 dB).
- Your presets and settings are saved with the DAW project, separately for each instance. The apps keep them between runs.
- MASTER is the only parameter a DAW can automate for now.
- **Android** (7 or newer, 64-bit): the line at the top shows the audio buffer and the delay Android reports. "Audio and
  MIDI" changes the buffer: a smaller one has less delay, and if dropouts start to count up it is too small.

## Building

Clang, CMake 3.22 or newer, Ninja, and Python 3 with Pillow. JUCE is downloaded, or set `-DEVI_JUCE=` to a checkout.

```
CC=clang CXX=clang++ cmake -S plugin -B build/plugin -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build/plugin
ctest --test-dir build/plugin --output-on-failure
```

On Windows: `cmake -S plugin -B build/plugin -G "Visual Studio 17 2022" -A x64 -T ClangCL`.

Android, with its SDK installed and `EVI_JUCE` set to a JUCE checkout: `cd plugin/android && ./gradlew assembleRelease`.

`.github/workflows/plugin.yml` builds the Windows and Android versions, and a release attaches them.

A new version of the Android app installs over the old one only if both are signed with the same key. To make one, once:

```
keytool -genkeypair -keystore evi.keystore -alias evi -keyalg RSA -keysize 3072 -validity 10000
base64 -w0 evi.keystore
```

Save the second command's output as the repository secret `ANDROID_KEYSTORE`, and the password as `ANDROID_KEYSTORE_PASSWORD`.
Keep a copy of the file and of the password: they can't be replaced. Without the secrets, a release has no Android app.

## How it works

- `core/`: the firmware's app, voice and effects as one unit, through the simulator (`host/windsynth_host.c`).
- `virtual-fm1/`: parts of Virtual FM-1.
- `src/EviEngine`: one EVI at the host's sample rate. The audio thread renders and takes MIDI; another thread runs the
  screen, as the FM-1's main loop does.
- `src/EviProcessor`, `src/EviEditor`: the plugin and its window.
