# Need for Speed: Most Wanted for Android

An unofficial native Android port of *Need for Speed: Most Wanted – Black Edition* (2005) for the original Xbox. Play with touch controls, a gamepad or a keyboard, and adjust graphics settings for your device.

> [!IMPORTANT]
> You need your own copy of the **US Xbox Black Edition**. Game files and optional mods are distributed separately by their respective rights holders.

## Requirements

| Component | Minimum |
| --- | --- |
| Android | Android 13 |
| CPU | 64-bit ARM (ARM64) |
| Graphics | Vulkan 1.1 |
| Memory | 4 GB RAM |
| Storage | 4 GB free, plus space for mods |

High-resolution texture packs may require additional memory.

## Getting started

1. Install the APK and open **Most Wanted**.
2. Grant file access when prompted so the game can read your files and save progress.
3. Copy your Xbox disc image (`.iso`) into `/storage/emulated/0/MostWanted/`. If you have already extracted the disc, copy both `default.xbe` and the entire `NFS` folder into that directory instead.
4. Open **Most Wanted** again to start playing.

You can also use a folder named `MostWanted` at the root of an SD card.

## Controls and settings

Open **Options → Controls** to assign a primary and an optional secondary input to each driving action. Assigning an input that is already in use clears its previous slot. For example, you can keep the face buttons for acceleration and braking while using the right stick as a second set of pedals.

Tap the gear icon or press **F10** to open Android settings. The Android Back button acts as Start.

- **Touch controls** — Move and resize buttons, adjust opacity and reposition the HUD.
- **Graphics** — Adjust render resolution, frame rate, V-Sync, anti-aliasing, shadows and reflections.
- **Music** — Add tracks to `MostWanted/music/` and choose when they play in **My Music**.
- **Saves** — Find game saves in `MostWanted/hdd/` and automatic backups in `MostWanted/backups/saves/`.

## Optional mods

Open **Most Wanted Mods Loader**, choose **Install from file** and select a supported ZIP, 7z or RAR archive. Choose a texture resolution if prompted, then restart the game. To uninstall a mod, select **Remove** and restart.

The loader supports compatible add-on cars, replacement cars and texture packs, including **NFSMW ReTex 2.02**. **NFSMW SunSet 1.15.2** support is experimental. Weather, lighting and other effects may look different from the PC version. Windows plugins cannot run on Android.

## Credits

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

The source code is licensed under the [GNU General Public License v3.0](LICENSE). The vendored SDK retains its [MIT license](sdk/LICENSE), and third-party libraries retain their respective licenses.

The game, its assets and the original third-party mods remain the property of their respective rights holders and are not licensed by this repository's source code license. Obtain mod files directly from their authors and respect their distribution terms.

*Need for Speed* is a trademark of Electronic Arts Inc. This project is unofficial and is not affiliated with or endorsed by Electronic Arts.
