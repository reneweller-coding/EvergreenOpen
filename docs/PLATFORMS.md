# Platforms: Windows, Linux / Steam Deck, Android

Evergreen Open is one code base on raylib 5.5 (vendored in `third_party/raylib`). This page says what builds where,
how the GLSL ES path is tested, how the Android APK is made, and how the touch layer works.

| Target | How | Result | Graphics |
|---|---|---|---|
| Windows x64 | `cmake --preset msvc` + `cmake --build --preset msvc` | `bin/msvc/Evergreen.exe` | OpenGL 3.3 core, GLSL 330 |
| Linux x86-64 / Steam Deck | `cmake --preset linux` + `cmake --build --preset linux` | `bin/linux/Evergreen` (libstdc++/libgcc static; needs only libc, libm; X11/GL are loaded at run time) | OpenGL 3.3 core, GLSL 330 |
| Linux, GLES test build | `cmake --preset linux-gles` | `bin/linux-gles/Evergreen` | OpenGL ES 3.0 through EGL, GLSL ES 3.00 |
| Android arm64-v8a, x86_64 | `tools/build_android.ps1` | `bin/android/EvergreenOpen.apk` | OpenGL ES 3.0, GLSL ES 3.00 |

## Linux and the Steam Deck

Built in WSL (Ubuntu 22.04, GCC 11, CMake 3.22) in a directory on WSL's own disk (the repository is on a Windows drive,
which is slow to compile from):

    wsl -d Ubuntu-22.04 -- bash -c "mkdir -p ~/build/evergreen && cd ~/build/evergreen && \
        cmake -S /mnt/g/Tools/Games/Golf-platform -B . -DCMAKE_BUILD_TYPE=Release && make -j4"
    ./Evergreen --sim --check --suite physics --settings-dir /tmp/evs

(`cmake --preset linux` does the same inside the source tree, `build/linux`, result in `bin/linux`.) The source needed no
changes for GCC: the case of the includes was already right and there were no MSVC-only constructs. Results are in the
"Test results" section below.

## GLSL ES 3.00

`Shaders.h` and `FigureShaders.h` hold every program once, in a form both dialects accept; `shaderSource( dialect, body )`
adds the prelude. `defaultGlsl()` picks the dialect of the build (`EVERGREEN_GLES`, always on for Android); `Renderer`
and `Golfer` use it for every program.

What the ES path needed (all done):

* `precision highp sampler2D;` in the prelude (a fragment stage's samplers are `lowp` by default in ES, which would
  have crushed the shadow map's depth and the ground mask);
* the variable `patch` in the lit fragment stage is a reserved word in ES: renamed `blossoms`;
* raylib on ES 3: the bone matrices were uploaded without the transpose that the desktop path applies (the golfer
  exploded into spikes), `glDrawBuffersEXT` (an ES 2 extension function) was called instead of `glDrawBuffers`, and the
  Android backend always asked EGL for an ES 2 context. Small patches in the vendored raylib, each marked
  "Evergreen" (see "Vendored raylib patches" below);
* GLES 3 promises only 256 vertex uniform vectors (SwiftShader, the emulator's GPU, has exactly that), and the skinned
  programs' 72 `mat4` bones are 288 of them: they failed to link there. In the ES dialect the prelude defines
  `EVERGREEN_PACKED_BONES`: `SkinVs` and `FigureSkinVs` then take the bones as `vec4 boneMatrices[216]` (three rows per
  bone, 228 vectors with the other uniforms) through a function `bone( i )`; raylib's ES upload packs the first 12 floats of
  each matrix. The desktop path is unchanged (a screenshot comparison of the golfer, desktop against GLES, is identical).

How it is tested without a phone:

1. **`Evergreen --shader-check [--glsl es|desktop]`** opens a hidden window, compiles and links all 12 programs in the dialect
   and prints the driver's complaints (`src/ShaderCheck.cpp`). `--glsl es` on a desktop GL context works where the
   driver accepts `#version 300 es` (NVIDIA on this machine does, through ARB_ES3_compatibility). Exit code 0 when all
   programs link.
2. **A real GLES 3 context on the desktop:** `cmake --preset linux-gles` builds raylib with `GRAPHICS_API_OPENGL_ES3`
   (GLFW then asks EGL for an ES 3.0 context). In WSL with WSLg that context comes from Mesa (D3D12 on the real
   GPU), so the whole game runs on the ES path: `Evergreen --shader-check` and `--demo --screenshot ...` work there.
   On native Windows an ES context needs ANGLE, which is not part of the repository.

Render targets on ES: the HDR scene target (RGBA16F with a depth renderbuffer) and the quarter-size bloom targets need
`EXT_color_buffer_half_float` / `EXT_color_buffer_float` (nearly every ES 3 phone has them); if the driver refuses,
`Renderer::loadTarget` already falls back to the 8-bit target (no bloom, no tone curve). The shadow map is a depth
texture (`GL_DEPTH_COMPONENT24`, sampled as a plain texture and compared in the shader, which ES 3 allows).

## Android

Files: `android/AndroidManifest.xml` (package `de.evergreenopen.game`, label "Evergreen Open", minSdk 26, targetSdk 34,
landscape either way round, GLES 3.0 required, `hasCode=false`: a NativeActivity), `android/res_placeholder/` (a
placeholder adaptive icon: vector foreground and a colour), `tools/build_android.ps1`, the CMake presets `android`
(arm64-v8a) and `android-x64` (x86_64).

    .\tools\build_android.ps1                    # both ABIs in one APK: bin\android\EvergreenOpen.apk
    .\tools\build_android.ps1 -Abi x86_64        # only the emulator's
    .\tools\build_android.ps1 -Install           # adb install -r afterwards

What the script does (no Gradle): CMake + Ninja (Visual Studio's) with the NDK 27 toolchain per ABI, then `aapt2` (resources,
manifest, assets), the `libmain.so` files added to the zip, `zipalign`, `apksigner` with a test key that `keytool`
makes once in `work/android/debug.keystore` (git-ignored, like all `*.keystore`). Tools are looked for in
`C:\Android-Buildtools` (`ANDROID_HOME`, `JAVA_HOME` override).

* **Assets:** the APK carries `assets/assets/...` (the script adds the files to the zip itself with forward slashes: `aapt2 -A` on
  Windows writes sub-folder entries with backslashes, which the AssetManager cannot find), so `assetsDir()` returns the relative path
  `assets` on Android exactly as the desktop's fallback does, and raylib's `LoadFileData`/`LoadModel`/`LoadTexture`
  (which read through the AssetManager on Android) take the same path strings. The two `FileExists()` calls of
  `Golfer::load` became `assetExists()` (`Assets.h`): raylib's `FileExists` uses `access()`, which cannot see inside an
  APK. The font is embedded in the program as before.
* **Settings:** `settings.ini` lives in the app's internal storage (`internalDataPath`, `/data/data/de.evergreenopen.game/files`);
  `Platform.cpp` asks the NativeActivity for it. Window size and fullscreen are not saved on Android.
* **Icon:** the build uses `android/res/` (the PNG mipmaps that `tools/make_icon.py` will write) if that folder
  exists, else `android/res_placeholder/`.
* **Fullscreen:** the theme `EvergreenTheme` (Black.NoTitleBar.Fullscreen; from API 28 cut-out mode "short edges") plus a tiny Java class, `android/java/de/evergreenopen/game/MainActivity.java` (a `NativeActivity` subclass, manifest `hasCode="true"`): `onWindowFocusChanged`/`onResume` hide the status and navigation bars (`WindowInsetsController` on API 30+, sticky-immersive flags below). `build_android.ps1` compiles it with `javac --release 8` + `d8` into `classes.dex` inside the APK. Verified on the emulator: bars gone (Android shows its one-off "Viewing full screen" hint the first time; tap "Got it").
* **Window:** `InitWindow( 0, 0 )` on Android (the whole display; with a fixed size raylib letterboxes), no MSAA flag (the scene is
  drawn into render textures; phone EGL configs often lack multisampling and raylib then fails to create a context), the log
  level is INFO (`adb logcat -s raylib`).
* **Safe area:** `Platform.cpp::safeArea()` reads the root window insets and the display cut-out. The touch layer keeps its controls inside it (plus 4 mm); HUD, menus, scorecard, toasts and the other pages lay themselves out inside it too: `Ui::viewW()/viewH()` replace `GetScreenWidth()/Height()` in their layout code, `Game::draw` shifts everything by the inset (`rlTranslatef`), `Ui::mouse()` gives the pointer in layout coordinates, full-screen veils extend under the margin. Zero insets: layout unchanged. Desktop test: `--safe-inset L,T,R,B` (pixels).
* **UI scale:** `Ui::scale()` is inner height / 800 times a user scale: `--ui-scale K`, or automatically on Android and with `--touch` up to 1.15 on screens with a short side below about 11 cm (the main menu still fits at 2400x1080; 1.3 did not). On a touch screen the menu rows grow to about 8 mm (at most 11.5 % of the height; a 6.4" phone's rows were 5 mm; `menu::touchRowHeight()`), the lists grow with them (`Menu::touchFit()`) and scroll under the finger (`FingerListS`: a drag past 2.5 mm scrolls a row for each row's height, a tap acts when the finger lifts, a slim scroll bar shows how much more there is). Desktop and Deck are unchanged.
* **Lifecycle:** raylib blocks inside `EndDrawing` while the app is in the background (and keeps the GL context across pause/resume), so `main.cpp` writes the settings every 4 s on Android instead of only at exit. HOME then relaunch on the emulator: same process, rendering continues.
* **Density:** the touch layer sizes everything in millimetres from `AConfiguration_getDensity`; on the desktop
  `screenDpi()` pretends the window's short side is 68 mm, a phone, so `--touch` shows what a phone shows.
* **raylib's Android backend** maps a touch to the mouse; `Input::setTouchMode(true)` stops that from clicking through
  the controls, and the Back key is `ActionE::BACK`.

## Vendored raylib patches

All marked `Evergreen`, all needed by the ES path or the Android backend (upstream later versions fix most of them):

| File | Change |
|---|---|
| `src/rlgl.h` `rlActiveDrawBuffers` | ES 3 uses the core `glDrawBuffers` (the `EXT` function is an ES 2 extension that the NDK's libGLESv3 does not export: link error) |
| `src/rlgl.h` `rlSetUniformMatrices` | ES: uploads the bones as 3 vec4 rows per matrix (see GLSL ES above) |
| `src/platforms/rcore_android.c` | `EGL_CONTEXT_CLIENT_VERSION` 3 when raylib is built for ES 3 (was a fixed 2) |
| `src/utils.c` `android_fopen` | strips a leading `./` before asking the AssetManager (raylib builds `./assets/...` texture paths for glTF files) |

## Touch controls (`src/Touch.*`)

On for Android and, on Windows/Linux, with `--touch` (the mouse is one finger). It fills the same `InputS` as the keyboard and
the gamepad; the game's own code only gained a few additive lines in `Game.cpp` (one block in `frame()`, one call in
`draw()`, one in `init()`), a `m_touch` flag in the HUD context that hides the key hints, and `Input::setTouchMode()`.

| Mode (screen) | Controls |
|---|---|
| AIM | drag left/right on the scene = aim (0.7 rad per screen width, half while putting); big round **Schlag/Swing** button (a tap is the meter's click); club **+** (longer) / **-** (shorter), held = repeats (not in minigolf: only the putter); **Typ/Type** shot type; **Power**; **Blick/Look**; **pause**; the **spin pad**: drag the orange dot on the ball (it moves the impact point to the finger) |
| SWING | a tap anywhere clicks the meter (on touch-down, no delay) |
| flyover, flight, result, hole done | a tap goes on, a finger held skips / fast-forwards |
| menu pages with rows (`Menu::rowsTappable()`: main, setup, options, album, events ...) | only a Back circle top left; the content starts right of it (`Touch::menuGutter()`, `menu::pageSpan()`), a tap on a row acts when the finger lifts, a drag scrolls the list (mode `MENU_ROWS`) |
| title, scorecards, how-to cards, the notice board | no circles: a tap anywhere goes on (mode `TAP`, `Menu::tapAnywhere()`); the d-pad mode `MENU` is left as a fallback |
| the computer plays (`--demo`) or a gamepad is in use on Android | nothing shown |

Every control is a circle of at least 9 mm (usually 14-24 mm) inside the safe area; a finger counts 12 % outside the rim. Putting hides
type, power and spin; minigolf hides the club buttons as well (`TouchViewS::m_clubs`). The `touch` sim suite (`--sim --check --suite touch`, in ctest) checks sizes, safe-area containment and
non-overlap on four screens (1280x720, 2400x1080, 1920x1200, 1600x720) and what fingers do to the input (tap, hold, repeat, drag
direction and amount, the spin pad landing on the finger, the menus, the Back circle's gutter, the touch rows, the finger on a list).

Screenshots of the layer (hidden window, nothing covers the screen):

    bin\msvc\Evergreen.exe --play --no-intro --hole 2 --touch --size 1280x720 --mute --settings-dir work\settings ^
        --screenshot work\shots\touch_aim_1280.png --shot-at 1.2 --quit-after 1.4
    ... --size 2400x1080 ...              # phone ratio
    bin\msvc\Evergreen.exe --title --touch --size 2400x1080 ...   # the menu fallback

## Test results (2026-12-11)

| What | Result |
|---|---|
| Linux (WSL, GCC 11, Release, static libstdc++) build | compiles and links without source changes; `ldd` shows only libm and libc |
| Linux `--sim --check --suite physics / holes / settings / touch` | 49 / 1410 / 10 / 33 checks, 0 failed (holes takes 134 s). `settings` needs `EVERGREEN_SETTINGS_DIR` (ctest sets it) |
| Linux `--sim --check --suite critters` and Windows the same | **1 failed on both** ("after thousands of random events the critters stay valid and on dry, allowed ground (5 wrong)"): not a platform issue, it is in master's critter code |
| Windows `--shader-check` desktop / `--glsl es` (NVIDIA, ARB_ES3_compatibility) | 12 programs, 0 failed, both dialects |
| `linux-gles` (Mesa D3D12 under WSLg, a real ES 3.0 context): `--shader-check`, `--demo --screenshot` | 12 programs, 0 failed; the game renders like the desktop (HDR, shadows, golfer) |
| Windows touch screenshots 1280x720 and 2400x1080 (`--touch`, hidden window) | looked at; layer correct, no overlaps, key hints hidden |
| Android APK, arm64-v8a + x86_64 | `bin/android/EvergreenOpen.apk`, 14.3 MB, signed v2/v3, package `de.evergreenopen.game`, minSdk 26, targetSdk 34, GLES 3.0 required |
| Android emulator (`EvergreenTest`, API 34 google_apis x86_64, headless `-no-window -no-audio -gpu swiftshader_indirect`) | installs, starts, no crash: title menu, round start, flyover, aim with the touch layer, golfer, swing meter. Taps and a swipe sent with `adb shell input` operated the d-pad/OK button, skipped the flyover, aimed (swipe) and started the meter (swing button). A software GPU at 2400x1080 with the 4096 shadow map runs at roughly one frame a second; frame times on a phone are untested |

Not tested: screen-off/on on the emulator (the emulator process died during that test, unclear why), a physical phone (arm64 code was compiled and linked, never run), the real sticky immersive mode, the cut-out insets on a
device with a camera notch other than the emulator's Pixel 6 profile, sound on a device, gamepad on Android, the HDR render target on GPUs without
`EXT_color_buffer_half_float` (the fallback is in the code), multi-touch beyond what the `touch` suite simulates, `tools/make_icon.py`
icons (not written yet; the placeholder is used). The HUD and menus ignore the safe area (only the touch layer honours it): a HUD panel
sits at the very edge under a cut-out.

## Command lines

| Option | Meaning |
|---|---|
| `--touch` | the touch layer on, the mouse acts as a finger |
| `--safe-inset L,T,R,B` | pretend a safe area (pixels) |
| `--ui-scale K` | HUD and menus K times larger |
| `--shader-check [--glsl es\|desktop]` | compile and link every program in a dialect, print the driver's messages |

## Edits outside the platform lane

`Shaders.h` (prelude + `defaultGlsl()` + the `patch` rename), `Renderer.cpp` and `Golfer.cpp` (use `defaultGlsl()`; `assetExists()`),
`Config.h/.cpp` (three options, Android paths), `Game.h/.cpp` (touch hooks), `GameHud.h/.cpp` (`m_touch`), vendored raylib
(three patches above), `CMakeLists.txt`/presets (touch suite in ctest).

## The emulator, step by step

    # one-off: an AVD from the installed image (no download)
    avdmanager create avd -n EvergreenTest -k "system-images;android-34;google_apis;x86_64" -d pixel_6
    emulator -avd EvergreenTest -port 5580 -no-window -no-audio -no-boot-anim -no-snapshot -gpu swiftshader_indirect
    adb -s emulator-5580 install -r bin\android\EvergreenOpen.apk
    adb -s emulator-5580 shell am start -n de.evergreenopen.game/de.evergreenopen.game.MainActivity
    adb -s emulator-5580 exec-out screencap -p > shot.png
    adb -s emulator-5580 logcat -d -s raylib          # raylib's log (INFO on Android)
    adb -s emulator-5580 emu kill                     # when done

## After the merge with master (2026-12-11)

The new figure shaders carry the ES changes too (`bone( i )` / packed bones in `FigureSkinVs`, outline pass included); `--shader-check`
is 12/12 in both dialects, the round-headed golfers render on the emulator. The new menus hit-test the mouse themselves, and a
touch on Android arrives as a mouse click, so tapping a menu row works; the d-pad of the touch layer overlaps the wide setup page
(it is only the fallback). On a software-GPU emulator a tap shorter than a frame is lost: use `adb shell input swipe x y x y 1500`
for a long press. Audio (raylib device, miniaudio through AAudio) opens on Android without errors.

## Android bring-up on current master (2026-12-11)

The APK (x86_64 + arm64-v8a, with music, sound and voices) is 35.4 MB. Started on the emulator: title, main menu, setup page, flyover of the first hole; no crash, no ANR. Fixed: the critter/decor shader was built in the desktop dialect (`Critters.cpp` now uses `defaultGlsl()`). Audio and voices are read through `LoadFileData`/`assetExists` (already so in `Audio.cpp`). Known: on wide menu pages (setup) the touch layer's Back circle overlaps the left edge of the panel; the weather pill under the minimap is touched by the Swing button's rim; the debug key is made once per machine, so an APK from another machine must be uninstalled first (`INSTALL_FAILED_UPDATE_INCOMPATIBLE`).

## Performance profiles, the frame rate, the APK's size (0.5)

`pickRenderProfile()` (`Renderer.cpp`) chooses what high and medium spend on the machine (see docs/ARCHITECTURE.md,
"Rendering notes"). On Android by `deviceMemoryMb()` (sysconf) and the GL_RENDERER name:

| Profile | When | Shadow map | Mirror | Far versions / tufts | Detail textures | Scene scale | fps |
|---|---|---|---|---|---|---|---|
| `phone-low` | Adreno 4xx/5xx, Mali-G3x/G5x/T, PowerVR, software GPUs, or under 3.5 GB | 1024 | 1/4, every 2nd frame | 0.5 / 0.5, 40 % grass | 256 | 0.67 | 30 |
| `phone-mid` | the rest | 2048 | 1/4, every 2nd frame | 0.6 / 0.6, 55 % grass | 512 | 0.8 | 30 |
| `phone-high` | Adreno 7xx/8xx, Immortalis, Xclipse, Mali-G610/G615/G710/G715/G720/G77/G78 with 7 GB or more | 2048 | 1/4, every 2nd frame | 0.75 / 0.8, 75 % grass | 512 (as shipped) | 1.0 | 60 |
| `deck` | `runningOnSteamDeck()` | 2048 | 1/4, every 2nd frame | 0.75 / 0.8, 75 % grass | as shipped | 1.0 | vsync |
| `desktop` | everything else | 4096 | 1/2, every frame | 1 / 1 | as shipped | 1.0 | vsync |

Options -> Display -> "Bildrate / Frame rate" (automatic, 30, 60; key `fps_cap`) overrides the cap. GPU-class lists are a
first guess: no phone has run them yet (the emulator's SwiftShader counts as `phone-low`).

The APK (arm64-v8a + x86_64) is 28.8 MB (was 35.4 MB): the Quaternius textures are gone and the clip libraries hold
only the clips in use (`tools/strip_glb.py`).

Steam Deck, 1280x800, `--bench` (hidden window, the GPU at up to 1.6 GHz), Lindenhain 2 on high while aiming: frame
median / 95 % 11.1 / 15.2 ms -> 7.3 / 8.5 ms (the computer playing the hole: 9.4 / 14.4 -> 6.0 / 8.4 ms; medium was
7.0 / 9.1 and is now 6.0 / 7.5); the GPU's mean per pass: shadow map 1.48 -> 0.57, mirror 2.26 -> 0.27, scene 7.52 ->
5.69 ms. To the title: Deck 3.1 s -> 1.4 s, Windows 2.1 s -> 0.9 s.

## The version for phones, and the emulator (0.9, 2026-12-24)

`tools/build_android.ps1 -Release` leaves out `android:debuggable` and the signature; `tools/sign_android.ps1` signs, in the author's own
terminal, with the key only the author has. Tried with a throw-away key: signed, verified, installed, started; a crash made on purpose
is in `Android/data/de.evergreenopen.game/files/evergreen.log` and `crash_lines.py` names its lines.

The emulator is no judge of the picture. With `-gpu swiftshader_indirect` (the processor draws) no frame of the terrace arrived within
22 s, in 0.7.0, 0.8.0 and 0.9.0 alike. With `-gpu host` (RTX 5090) most starts are right at about 20 frames a second, but some are not:
no shadows, no golfers, black or huge decorations, or no picture at all, for as long as the run lasts, in 0.8.0 as well. The game's log
is the same line for line in good and bad starts, without a GL error of the game's own in the starts looked at; the same renderer on
Mesa's GLES 3.0 (preset `linux-gles`) gave the same picture four times out of four (under WSL a start with a picture takes 37 s, with
desktop OpenGL just the same: a limit of 22 s is too short there). So the emulator's translation is the likely cause.
**Only a real phone can settle it.**

## Version 0.6.0 on the emulator (2026-12-23)

The APK is 31.3 MiB (32.9 MB), `versionCode` 2. On `EvergreenTest` (`-read-only`, port 5586, `-gpu swiftshader_indirect`) it
installs, shows `versionName` 0.6.0 and reaches the title (the clubhouse in its Christmas look, chosen by the real date);
logcat shows no crash, no FATAL, no ANR. Nine of ten starts got their window after 1-17 s; one, a few seconds after the
install and with the test suites running beside it, still showed the system's start picture after 100 s (raylib was
waiting for the window). It did not happen again in eight starts in a row; the cause is not known.

**The signing key is made per working copy** (`work/android/debug.keystore`, git-ignored): an APK built in another worktree
has another signature. Android then refuses the update (`INSTALL_FAILED_UPDATE_INCOMPATIBLE`), and uninstalling first
deletes the save. 0.5.0 (`dist` of master), master's own key and the 0.6.0 of the worktree `final6` are three different
ones. For a phone build the APK in the main working copy, always with the same key, and keep a copy of that key.

## Version 0.5.0 on the emulator (2026-12-18)

The APK (arm64-v8a + x86_64, music, sound and voices) is 30.8 MiB (32.3 MB), under the 40 MB goal. On an AVD of its own
(`EvergreenFinal5`, API 34 google_apis x86_64, `-gpu swiftshader_indirect`, port 5582) it installs, shows `versionName`
0.5.0, starts on the clubhouse terrace (title and main menu, the play setup with the companion, ball and trail rows, the
cosy page) and plays the minigolf garden (lane 1 with the touch layer); logcat shows no crash, no FATAL, no ANR of the
game itself.

Found afterwards (2026-12-18, own AVD `EvergreenDroid`, `-read-only`, ports 5570-5574): **the emulator process itself dies
(exit 139, no tombstone, no GL error, the game logs nothing) on 0.5.0 with no input at all**, about a minute after the title
hole's first frames (those take ~40 s on the software GPU), twice in a row; the "second hole build" was only where it had been
noticed. The cause is **not found**. Lifetimes of the emulator with the same APK (the machine was busy with builds, so only
a rough order): plain 0.5.0 ~1 min (twice); the critters' draw switched off (test switch, removed again) ~3 min; the vertex
merging of `MeshBuilder::build()` off (`debug.ev.noidx 1`) ~7 min, during which it went through the title, the menus,
"Los geht's!" (the second hole build), the flyover and to the aim screen of hole 1 (tee screenshot taken: touch layer,
golfer, minimap, power bar), and then died the same way; a second run with the merge off (default APK of that time) died after ~3 min, still
exit 139 (so the merge is not the cause, lifetimes of 1-7 min only scatter with the machine's load). The emulator's host dies
after an amount of rendering work and no hole change is needed; which 0.5 addition feeds it is not isolated (candidates: the
merged meshes drawn through a 16-bit index list with `glDrawElements`, the toon-shaded critters, the shadow sampler
on unit 15 and its `glBindSampler`, the render-target sizes of `phone-low`). A leak in the host's GL translator or in
SwiftShader's JIT cache over thousands of draws is the best guess, not shown.

Ruled out: a leak of meshes or textures at the hole change (the desktop's `EVERGREEN_GL_CHECK=1` is clean and the crash needs
no hole change), the lazily compiled critter program (compiled in all runs; without critters it still died), worker threads
(no GL on them), the `phone-low` profile as such. Not tried for lack of time: `hw=0` (no comparing sampler, `debug.ev.rp`),
`shadow=512` / `scale=0.5` (smaller targets), a run of the 0.4.0 APK for as long (the report says it reached a round; its
lifetime was not measured), and a run with `-gpu swiftshader_indirect` on another emulator version.

New helper `debugSwitch( "name" )` (`Platform.h`): the environment variable `EVERGREEN_<NAME>`, on Android the property
`debug.ev.<name>` (an app has no environment from outside). `EVERGREEN_RP` goes through it, so profiles can be tried on the
emulator without a rebuild: `adb shell setprop debug.ev.rp "shadow=512,hw=0,scale=0.5"` before starting the game (also
`debug.ev.noidx 1`).
`-gpu guest` does not get past the splash (no GLES 3 there). On a slow software GPU a tap shorter than a frame is lost:
hold taps for 1.5-2.5 s (`adb shell input swipe x y x y 2000`); the play setup's list does not scroll by dragging, the
d-pad key (`input keyevent 19`) reaches "Los geht's!".
