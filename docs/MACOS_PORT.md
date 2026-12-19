# macOS port plan (Apple Silicon)

Goal: a native macOS build for Apple Silicon. It builds the Android runtime
(`android/app/src/main/cpp`), which is mostly POSIX and already runs the lifted
game on ARM64, as a macOS executable, with Direct3D 9 going through DXVK native
1.9.2b on MoltenVK (Vulkan on Metal) and SDL3 for the window, input and audio.
The Windows host (MSVC x86 only) and the Android build stay as they are: macOS
changes sit behind `__APPLE__`.

Nothing derived from the game (generated C, `work/`, binaries, `.app` bundles)
is committed or published, as for the rest of the project.

## Status

| Step | State |
|---|---|
| 1. Toolchain on macOS | ✅ done |
| 2. Runtime compiles on macOS | ✅ done (`host_platform.h`, strict `-Werror` build) |
| 3. Game exe version | ⏸ planned, not started: add 1.0 as a second version (below) |
| 4. Generate the C on macOS | ⏳ needs step 3 |
| 5. Boot without graphics | ⏳ |
| 6. Graphics through MoltenVK | ⏳ |
| 7. Input and audio | ⏳ |
| 8. App bundle and polish | ⏳ |

## 1. Toolchain on macOS

Sibling checkouts, as the CMake files expect:

```
~/git/nfsu1-recompiled      this repository
~/git/pcrecomp              sp00nznet/pcrecomp at 35548b8 + nfsu2-recompiled/patches/pcrecomp (git am)
~/git/nfsu2-recompiled      codepdbh/nfsu2-recompiled (DXVK recipe; prepared tree in build/dxvk-source)
~/git/reference/dxvk-native Joshua-Ashton/dxvk-native, tag native-1.9.2b (c8dc91fa)
```

```bash
brew install molten-vk vulkan-loader vulkan-headers glslang spirv-tools sdl3
python3 -m venv work/.venv && work/.venv/bin/pip install pefile capstone
python3 ports/dxvk_android/prepare.py ../reference/dxvk-native ../nfsu2-recompiled/build/dxvk-source
python3 ports/dxvk_android/shaders.py ../nfsu2-recompiled/build/dxvk-source
```

## 2. Runtime compiles on macOS

`host_platform.h` holds the calls that differ between Android/Linux and macOS
(thread ids, fault-free memory reads, anonymous files, descriptor paths, `stat`
times, socket flags). `crash_report.h` reads the Darwin thread state;
`host_performance.h` uses QoS classes, since macOS has no CPU affinity. Checked
with Apple clang and the Android build's `-Wall -Wextra -Werror`; the helpers and
the guest memory and heap self-tests pass on macOS with 16 KB pages.

## 3. Game exe version (planned, not started)

The repository's addresses (`config/`, `src/runtime/widescreen.c`,
`src/runtime/overrides.c`, the runtime, `scripts/abk_module.py`) target a
`Speed.exe` 1.4 with SHA-256 `c0fad450…c074b7`. That file is not an official EA
release: the official 1.4 patch produces an exe still wrapped in SafeDisc, with
its code encrypted, which cannot be lifted.

Plan: support the 1.0 exe as shipped on the disc (PE timestamp 2003-10-31,
3,121,152 bytes, SHA-256 `41629b04…6d8e67d`) as a second version, next to 1.4:

- per-version address tables (for example `config/1.0/` beside the current
  files), chosen by the exe's hash in the scripts and the runtime; the "game
  profile" that `docs/AUDIT.md` already plans;
- for booting: the 3 overrides (found by bytes), the sound-bank call table, the
  asset guards and the image checks in the runtime;
- later: the 73 widescreen hooks, located by the WidescreenFix byte patterns
  (`scripts/widescreen_sites.py`);
- the runtime maps the exe's data at run time, so the game folder must hold the
  same exe that was lifted.

## 4. Generate the C on macOS

`scripts/data_seeds.py`, `run_lift.py catalog`/`lift` and `abk_module.py` are
plain Python and run here. Check the counts against the README (22,751
functions, 23 sound-bank blocks for 1.4; 1.0 will differ).

## 5. Boot without graphics

A macOS executable with the runtime and the generated C that runs the game's
CRT start-up until its first Direct3D call, as upstream NFSU2's
`tests/android_runtime` harness does on Linux. Also:

- remove the 5-minute start-up deadline the non-Android path sets;
- give the game log and the crash report a macOS location (they find their
  Android path from `/proc/self/cmdline`).

## 6. Graphics through MoltenVK

A Metal surface (`VK_EXT_metal_surface`) in `ports/dxvk_android/android_wsi.cpp`
next to the Android and Xlib ones, linked against Homebrew's Vulkan loader and
MoltenVK. Fixes an earlier NFSU2 macOS port reports needing
(github.com/daniiichan/Need-for-Speed-Underground-2-macOS; no license, used as a
reference only):

- create the `CAMetalLayer` on the main thread;
- a DXSO duplicate shadow-sampler binding that MoltenVK rejects;
- no culling on the swap-chain blit;
- mouse events routed to the guest pointer.

Milestone: the front end on screen.

## 7. Input and audio

SDL3: keyboard to DirectInput scan codes, gamepads through `setGuestPad`, mouse
through `setGuestPointer`, and an SDL audio stream that pulls from the existing
mixer (in place of AAudio), paused with the guest.

## 8. App bundle and polish

A `.app` that asks for the game folder, the widescreen option, docs. Source
changes can then go upstream as pull requests.
