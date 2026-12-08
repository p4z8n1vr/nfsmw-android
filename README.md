# Need for Speed: Most Wanted for Android

An unofficial native Android port of the original Xbox version of *Need for Speed: Most Wanted - Black Edition* (2005), maintained as a personal development project.

The original x86 game code is statically recompiled ahead of time using [XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) and built for ARM64. Rendering is handled by Vulkan, with SDL3 providing windowing, input and audio. The project-owned Android application layer, including Mods Loader, has been rewritten in Kotlin; the native runtime and renderer use C++23. No emulator, Wine or DXVK is required.

> [!IMPORTANT]
> This repository is maintained for personal use and experimentation only. It is not intended for a public APK release or public distribution of game files or third-party mod assets. Development is ongoing, and feature completeness and device compatibility are not guaranteed.
>
> A legally acquired copy of the supported Xbox game is required. Game assets and third-party mod packages must be supplied separately.

## Project scope

The existing native port is the foundation of this project. Its current development focus is optional native compatibility with two PC graphics mods:

- **NFSMW ReTex 2.02**: High-resolution texture replacements.
- **NFSMW SunSet 1.15.2**: Time of day, weather, lighting and graphics effects.

The goal is to reproduce the original mods' visual appearance, configuration and runtime behavior as faithfully as possible using the Android Vulkan renderer. This is a compatibility layer, not a permanent graphics overhaul. Mod-specific rendering should be enabled only when its corresponding resources are installed and valid. Removing the mods should restore the port's unmodified rendering behavior after restarting the game.

ReTex and SunSet are intended to work independently as well as together. Their original PC executables, plugins and assets are not bundled with the application.

## Features

### Graphics and controls

- Adjustable render resolution (20–200%), V-Sync, frame rate limits and FPS counter.
- Anisotropic filtering, FXAA, SSAA 2x and screen filters.
- Widescreen (Hor+), game-specific quality settings for reflections, shadows, particles, rain, screen raindrops, yellow tint and motion blur.
- Customizable Xbox-style touch controls, opacity, scale, layout and HUD positioning.
- SDL3-compatible controllers with rumble and rebindable keyboard controls.
- Touch navigation in game menus and an in-game reset-car button.

### Gameplay and accessibility

- Android options integrated into the main and pause menus.
- Game languages: English, French, German, Italian and Spanish. Indonesian localization is available for the settings panel.
- Automatic, mono, stereo or 5.1 surround audio; background pause for gameplay and sound.
- Optional movie skipping, custom music and gameplay cheats.
- Save backups and recovery from interrupted writes.

The settings panel is accessible through the on-screen gear or **F10** on a keyboard. Android's Back button acts as the Xbox Start button.

### Mods Loader

The separate Mods Loader application entry point supports locally supplied archives and performs conversions on the device.

- Add-on and replacement cars designed for the PC version.
- Texture packs using NextGenGraphics metadata or TexWizard mappings.
- Texture resolution selection, replacement mipmaps and optional flare profiles.
- SunSet configuration and resource import, with native rendering support developed incrementally.
- Installation and removal of mods without permanently altering the original game assets.

### Custom music and cheats

Place MP3, M4A/AAC, OGG, Opus, FLAC or WAV files in `MostWanted/music`. Use the naming convention `Artist - Title`; subdirectories are treated as albums. The **MY MUSIC** settings control playback order, EA Trax selection and menu/race availability. Music follows the game's volume settings and song banner.

Optional cheats include infinite nitrous, infinite speedbreaker, maximum cash, no police, unlock all, no traffic and automatic shifting in drag races.

## Graphics mod compatibility

| Feature | Status |
| --- | --- |
| ReTex / TexWizard texture pack import | Implemented |
| Combined texture and flare profile installation | Implemented |
| SunSet resource import and YAML configuration | Implemented |
| Time of day, weather interpolation and rain/wetness simulation | Implemented; calibration ongoing |
| Atmospheric sky, sun, moon and textured clouds | Implemented; visual calibration ongoing |
| Weather-driven fog and world lighting | Implemented; initial Android validation completed |
| Directional world lighting and material shading | In development |
| Dedicated car and tunnel lighting | Planned |
| ReTex normal and specular map shading | Planned |
| Wet-road reflections, rendered rain and lightning effects | Planned / incomplete |
| Dynamic spotlights, vehicle lights and emissive textures | Planned / incomplete |
| SunSet-specific bloom, exposure, god rays and motion blur | Planned / incomplete |
| Full PC visual and functional parity | Not yet achieved |

The existing fog and world-lighting implementations are compatibility approximations rather than complete reproductions of the original PC shader pipeline. Simulation of a weather or lighting state does not imply that every corresponding visual effect is implemented. Full parity remains a development target.

## Installation

### Requirements

| Component | Requirement |
| --- | --- |
| Android | 13 or newer (API 33+) |
| Architecture | ARM64 (`arm64-v8a`) |
| Graphics | Vulkan 1.1-capable GPU and driver |
| Memory | 4 GB baseline; additional memory may be needed for HD texture packs |
| Storage | At least 4 GB for game files and saves, plus space for mods |

The supported game image is the **USA Xbox Black Edition**. The expected SHA-1 of `default.xbe` is:

```text
f636a16af04171089f879a4bed646e185c734233
```

### Game files

1. Install a locally built APK.
2. Open Most Wanted and grant all-files access.
3. Place your own Xbox disc image (`.iso`) in `/storage/emulated/0/MostWanted`, or copy `default.xbe` and the disc's `NFS` directory there. A `MostWanted` directory at the root of an SD card is also supported.
4. Launch the game after the files have been detected.

### Installing and removing mods

1. Open **Most Wanted Mods Loader**.
2. Select **Install from file**, or open/share a supported archive with Mods Loader. Local ZIP, 7z and RAR archives are supported where the archive contents match a supported mod format.
3. Choose a texture resolution when prompted for a texture pack.
4. Launch the game. To remove a mod, select its **Remove** action in Mods Loader and restart the game.

For combined SunSet and ReTex testing, follow the original mods' documented pack ordering where applicable. Windows ASI/DLL plugins are not executed by this port. Use the authors' original mod packages rather than redistributed copies.

### Storage

| Path (relative to `/storage/emulated/0/MostWanted`) | Purpose |
| --- | --- |
| `hdd/` | Game saves |
| `backups/saves/` | Save backups (up to ten) |
| `logs/` | Runtime and crash logs |
| `mods/` | Installed mod data and overrides |
| `music/` | Custom music |

App-specific settings (`mostwanted.toml`, `android.toml`, `layout.toml`) and the shader cache are stored in the application's external files directory under `Android/data/com.p4z8n1vr.nfsmw/files/`. Keep a backup of your saves before changing application packages or installing development builds.

## Building from source

This repository is intended to be built locally for personal use. The Android build consumes the recompiled Xbox game code and requires the original supported `default.xbe`.

### Toolchain

The versions below reflect the checked-in build configuration. Consult `CMakeLists.txt`, `app/build.gradle`, `build.gradle` and the Gradle wrapper for subsequent changes.

| Component | Version |
| --- | --- |
| Native language | C++23 |
| Android application | Kotlin |
| Android compile SDK | 37, minor API level 2 |
| Android target / minimum SDK | 37 / 33 |
| Android NDK | 30.0.16248370 |
| CMake (Android) | 3.31.6 |
| Android Gradle Plugin | 9.5.1 |
| Gradle wrapper | 9.9.1 |
| SDL3 | 3.4.20 |
| glslang | 16.6.0 |
| toml++ | 3.4.0 |
| Dear ImGui | 1.93.0 |
| yaml-cpp | 0.9.0 |

Use a JDK compatible with the configured Android Gradle Plugin and Gradle wrapper. Java 17 is the application source/target compatibility level, not necessarily the required Gradle runtime version.

### Android (Linux / Debian build host)

Prepare the Android SDK, NDK and CMake from the versions above. Set up the SDK location and JDK, and place your legally acquired `default.xbe` in `assets/`.

Generate the recompiled code before invoking Gradle. The Linux script `build.sh` includes the recompiler setup and generation steps, followed by a **Linux desktop build**; it is not an Android APK build script. If using an existing generated tree, ensure it matches the supported XBE and current recompiler configuration.

With `generated/game` and `assets/default.xbe` available:

```bash
./gradlew :app:assembleRelease
```

The APK is generated at `app/build/outputs/apk/release/app-release.apk`. Install it using ADB:

```bash
adb install -r app/build/outputs/apk/release/app-release.apk
```

The configured release signing key is used when available; otherwise the build configuration uses a debug signature. Keep signing keys outside the repository.

### Windows

The inherited `build.bat` workflow builds the recompiler, generates the C++ game code and invokes Gradle. It requires Visual Studio with C++ development tools, the configured Android toolchain and Python when extracting the XBE from an ISO. Check the script and current toolchain configuration before use.

### Linux desktop

The inherited native Linux x86-64 target uses the same game code and Vulkan renderer.

Install Clang, CMake, Ninja, Git, pkg-config, Python 3, Vulkan development headers and a Vulkan-capable driver. SDL3 is taken from the system when supported or fetched by the build.

Place the supported `default.xbe` in `assets/`, or an ISO in `assets/` or `iso/`, then run:

```bash
./build.sh
out/build/linux/mostwanted
```

Use `./build.sh debug` for verbose logs. F10 opens settings; F11 or Alt+Enter toggles fullscreen. Configuration, logs, saves and the shader cache are stored beside the executable. Linux support is inherited; current Android mod development is the primary focus.

The vendored runtime is in `sdk/`, with upstream revision information in `sdk/UPSTREAM_COMMIT`. The repository also provides `tools/car_mod.py` for offline car conversion.

## Development status and diagnostics

The inherited port documents successful boot, menus, career intro and race gameplay on a Xiaomi Pad 7 (Snapdragon 7+ Gen 3), with approximately 60 FPS in a race. This is a historical baseline, not a performance guarantee for current graphics mods.

Known inherited limitations include an occasional stalled story movie, unskippable engine cutscenes and incomplete original sun visibility tests. Current mod-specific limitations are listed in the compatibility table above.

Runtime logs are written to `MostWanted/logs/mostwanted.log`. Crash reports, when generated, are written to `MostWanted/logs/crash_<date>.txt` on the next launch.

For SunSet diagnostics on a rooted Android device:

```sh
su -c 'logcat -d -s BLACK' | grep 'sunset:'
```

Development validation covers the locally built APK, native C++23 host tests, day/night lighting, fog settings, mod removal and vanilla behavior. Full visual parity with the PC version and all regression cases have not yet been verified.

The inherited gameplay reference is available [here](https://youtu.be/x5bczwTuyhw).

## Credits

This project builds on the work of the original port and its upstream dependencies. All existing author and project attributions are retained.

- [XboxXBE-Recomp](https://github.com/TGP482/XboxXBE-Recomp) by **TGP482**: Static recompiler and portable Xbox kernel, XDK and Direct3D 8 runtime.
- [Black-Android](https://github.com/RanggaCasper/Black-Android) and [ShaolinMonks-Android](https://github.com/RanggaCasper/ShaolinMonks-Android) by **RanggaCasper**: Android host and renderer foundations.
- **Zukiru**: HDR screen filter.
- [bagasromadon](https://github.com/bagasromadon): Button design.
- [SDL](https://github.com/libsdl-org/SDL), [glslang](https://github.com/KhronosGroup/glslang), [toml++](https://github.com/marzer/tomlplusplus), [Dear ImGui](https://github.com/ocornut/imgui) and [yaml-cpp](https://github.com/jbeder/yaml-cpp): Supporting libraries.
- [xemu](https://github.com/xemu-project/xemu) and [Cxbx-Reloaded](https://github.com/Cxbx-Reloaded/Cxbx-Reloaded): Xbox hardware and API references used by XboxXBE-Recomp.
- [Apache Commons Compress](https://commons.apache.org/proper/commons-compress/), [XZ for Java](https://tukaani.org/xz/java.html) and [libarchive for Android](https://github.com/zhanghai/libarchive-android): Archive handling.
- The add-on car authors at [NFSAddons](https://nfsaddons.com/).
- **ARCHIE**: Original NFSMW SunSet mod; thanks also to CiPHER, Toru and the original mod's testers.
- The original **NFSMW ReTex** authors and contributors.
- [TexWizard](https://github.com/R-033/texwizard): Original PC texture replacement tooling and format reference.

## License and disclaimer

The source code is licensed under the [GNU General Public License v3.0](LICENSE). The vendored SDK retains its [MIT license](sdk/LICENSE), and third-party libraries retain their respective licenses. The personal-use development scope does not impose additional restrictions on rights granted under those licenses.

The game, its assets and the original third-party mods remain the property of their respective rights holders and are not licensed by this repository's source code license. Obtain mod files directly from their authors and respect their distribution terms.

*Need for Speed* is a trademark of Electronic Arts Inc. This project is unofficial and is not affiliated with or endorsed by Electronic Arts.
