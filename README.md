# Army of Two: The Devil's Cartel - PC Recompilation

[![Verified developer on RecompStore](https://recompstore.com/assets/press/verified-dark.svg)](https://recompstore.com/dev/brewsparrow)

<p align="center">
  <img src="docs/ArmyofTwo_TheDevilsCartel.jpeg" alt="Army of Two: The Devil's Cartel cover art" width="300">
</p>

> **Image notice:** I do not own this image. The *Army of Two: The Devil's Cartel* cover art is
> the property of its respective owners (Electronic Arts Inc.) and is included here for
> identification purposes only.

A static recompilation of the Xbox 360 version of *Army of Two: The Devil's Cartel* to a native
Windows executable, built on the [ReXGlue SDK](https://github.com/rexglue/rexglue-sdk). The
game's PowerPC code is translated to C++ at build time from **your own** disc dump; the SDK
provides the Xbox 360 kernel, GPU (Direct3D 12), audio and input.

This repository contains **no game code or data**. You need a legally owned copy of the game.

**Title Update 1 is required.** Put it in `title_update/` before building (see
[Title Update 1 and DLC](#title-update-1-and-dlc)). Builds without it are no longer supported: the
Chapter 18 and Chapter 35 crash fixes below only exist in the Title Update 1 build, and
`build_from_dump.bat` and CMake stop with an error when the update is missing.

## Windows setup video

[Watch the Army of Two: The Devil's Cartel Windows setup guide on YouTube](https://www.youtube.com/watch?v=8CrIisg1oZI).

## Project-side additions

On top of the plain recompilation:

- **Player settings window** (`F4`) - a themed settings page with only what players need:
  key bindings (with the game's action names), mouse sensitivity and invert Y, fullscreen,
  V-Sync, aspect ratio, image filter, texture filtering, mute. "Advanced settings" shows every
  SDK option.
- **Keyboard and mouse** - WASD movement, mouse look, LMB fire, RMB aim, Shift dash; all
  rebindable in the settings window or `settings/hardware.toml`.
- **Rendering fixes for this game** (see `thirdparty/patches/`):
  - HDR scene resolved and sampled as integers (the integer number format of 16-bit fixed
    textures, unsupported upstream) - without it the game renders almost black.
  - Memexport (GPU-written data) is copied back to game memory per changed value, queued
    instead of stalling - the game's GPU particles otherwise corrupt the job system or stutter.
  - Only the render results the CPU actually reads are copied back (the lighting input and the
    small exposure buffers), instead of every resolve.
  - The screen-space ambient occlusion pass renders as horizontal stripes under emulation and
    is replaced with "no occlusion" (`ao2dc_disable_ssao`).
  - Delayed render readbacks no longer overwrite the GPU's newer copy (smoke and other
    half-resolution effects were cut into 32-pixel blocks).
  - Sun and lens flares respect cover (SDK patch 0011). The game decides flare visibility with
    GPU occlusion queries, and three things were wrong:
    - The game's queries begin and end in neighbouring memory blocks. The SDK took that as an
      error and fell back to "always visible", so flares shone through walls and hills.
    - On the ROV path the depth test runs in the shader, so the host query counted hidden pixels
      too. While a query is open, pixels that fail the test are now discarded.
    - The game's flare test quads sit exactly on the far plane. Host far-plane clipping dropped
      them on some frames and made the sun rays flicker. Depth is now clamped instead of
      clipped, for draws inside a query only (`ao2dc_occlusion_no_depth_clip`, on by default).

    Player-verified in Cause and Effect: the rays stay steady facing the sun and disappear
    behind the hill. `ao2dc_occlusion_log` is an opt-in diagnostic: a summary once a second,
    and F9 traces the next queries.
- **Recompiler fixes** - PowerPC memory barriers (`sync`, `lwsync`, `eieio`) are emitted as fences
  instead of nothing, so the compiler cannot reorder the game's lock-free thread handoffs; the
  vector 2^x estimate (`vexptefp`) no longer wraps to huge values for very negative inputs (the
  audio mixer's decibel-to-gain conversions use it).
- **Audio** - a look-ahead limiter (`audio_limiter`, on by default) keeps the game's mix from
  hard-clipping when gunfire stacks several copies of a sound, and underruns fade instead of
  clicking. `ao2dc_audio_record` saves the last 90 s of the game's mix and of the device signal
  to `logs/` and enables the XMA diagnostics in the log.
- **XMA stream starts** - the game marks a new XMA voice's output valid before giving it any
  input. The SDK's first decode pass found nothing to decode and cleared that flag, so no audio
  was decoded before the game's first read. The game then took the ring as full and played one lap
  of whatever an earlier sound had left in it. The aim/zoom foley turned this into a loud burst.
  `ao2dc_xma_keep_valid` (SDK patch 0009, on by default) keeps the flag set when a pass wrote
  nothing. Run with `--ao2dc_xma_keep_valid=false` to go back to the old behaviour.
  Listening tests with diagnostics off: the Title Update 1 build is player-verified (Shooting Range
  on two launches, then further into the mission).
- **60 FPS (experimental)** - off by default (the original 30 FPS). Turn it on in the `F4` window
  (Display tab, "60 FPS (experimental)") or with `ao2dc_frame_rate = 60` in `settings/hardware.toml`;
  restart the game afterwards. It runs the game's own frame pacer and its tick-based systems at 60
  with bounded catch-up (`ao2dc_catch_up_steps`, default 8) so game speed stays normal when the
  GPU cannot hold 60 (`src/main_hooks/frame_rate_hook.cpp`). It is all or nothing: it only turns on
  when `video_mode_refresh_rate` is 60 (the default), otherwise the game stays at 30 and the log
  says why. Also set `readback_resolve = "fast"` (the shipped 30 FPS setting is `"full"`, which costs too much at 60 FPS).
- **Renderers: D3D12 (default) and Vulkan (optional, experimental, SDK patch 0024)** - the normal build
  (`build_from_dump.bat` or the `win-amd64-release` preset) contains both; no special build is
  needed. The game starts with D3D12. To use Vulkan, add this line to `settings/hardware.toml` and
  restart the game:

  ```
  gpu_backend = "vulkan"
  ```

  To go back to D3D12, delete that line (or set `gpu_backend = "any"` or `"d3d12"`) and restart.
  The renderer is chosen once at start; changing it always needs a restart. One run can also be
  started with `--gpu_backend=vulkan` on the command line. Vulkan needs a GPU driver with Vulkan
  support (the game loads the driver's Vulkan library at start; the build needs no extra tools or
  downloads for it). The game does not fall back to D3D12 on its own. From reading the code (not
  tested on a PC without a Vulkan driver): if Vulkan cannot start, the game stops at start and the
  log in `logs\` says why; remove the line to return to D3D12. Vulkan was tested on one AMD GPU (RX 7700 XT); D3D12 is the
  better-tested renderer. **Vulkan is experimental:** in a hand-played 1.7 test of the Prologue (1x,
  60 FPS mode) it looked right but its frame rate dipped quite a bit more than on D3D12, and the sun
  flickered a little in the "Permission to Engage" cutscene. The D3D12-only patches 0034-0036 do not
  apply to it. Split-screen on Vulkan was not tested for 1.7.
- **2x resolution scale (optional; SDK patches 0022-0024)** - renders the game at 2560x1440 instead
  of its native 1280x720. Off by default. To turn it on, add this line to `settings/hardware.toml`
  and restart the game:

  ```
  resolution_scale = 2
  ```

  To turn it off, delete the line (or set `resolution_scale = 1`) and restart; the scale is read
  only at start. It works on both renderers. Patches 0022/0023 fix what broke at 2x (a texture copy
  that removed the GPU device, and particles and smoke drawn wrong); 0024 adds the same fixes to
  Vulkan. Only 2x is tested: the setting accepts up to 8, but 3x and higher are not supported by
  this project. No extra build step or dependency is needed.

  Cost: 2x draws four times as many pixels, so how much it costs depends on the GPU. Measured on
  one PC (RX 7700 XT), Mission 7, a test build with this release's SDK patches, 1x vs 2x with
  everything else equal, one scripted run each. All 60 FPS runs used fast readback
  (`readback_resolve = "fast"`); all 30 FPS runs used the shipped full readback (`"full"`). Frame
  counts are exact: the game's frame-time log counts every frame, summed over the steady part of
  each run (loading excluded).

  60 FPS, fast readback:

  | Renderer | scale | frames (time) | average FPS | frames over 20 ms | frames over 25 ms |
  |---|---|---|---|---|---|
  | D3D12 | 1x | 7778 (130 s) | 59.8 | 114 (1.5 %) | 20 (0.3 %) |
  | D3D12 | 2x | 7531 (130 s) | 57.9 | 488 (6.5 %) | 54 (0.7 %) |
  | Vulkan | 1x | 7813 (130 s) | 60.1 | 32 (0.4 %) | 15 (0.2 %) |
  | Vulkan | 2x | 7615 (130 s) | 58.6 | 49 (0.6 %) | 17 (0.2 %) |

  30 FPS, full readback (shipped):

  | Renderer | scale | frames (time) | average FPS | frames over 36.7 ms | GPU readback wait |
  |---|---|---|---|---|---|
  | D3D12 | 1x | 3600 (120 s) | 30.0 | 51 (1.4 %) | 8.1 ms per frame |
  | D3D12 | 2x | 3602 (120 s) | 30.0 | 74 (2.1 %) | 15.2 ms per frame |
  | Vulkan | 1x | 3611 (120 s) | 30.1 | 33 (0.9 %) | 7.8 ms per frame * |
  | Vulkan | 2x | 3599 (120 s) | 30.0 | 33 (0.9 %) | 14.7 ms per frame * |

  At 30 FPS every frame takes about 33 ms, so the slow-frame line is 36.7 ms (10 % over). The
  readback wait is not measured the same way on both renderers: D3D12's comes from its 5-second
  log summaries (average over the windows above); * Vulkan's from a separate per-frame trace over
  the last 100 s of the same run. Compare 1x to 2x within one renderer, not across renderers.

  On this GPU 30 FPS holds at 2x, but the wait for the GPU at each frame's readbacks about doubles,
  so a slower GPU runs out of time sooner. At 60 FPS 2x adds frame-time spikes, more on D3D12. On
  weak GPUs, 2x is not suitable: an integrated GPU with about 2 compute units already needed about
  68 ms of GPU work per frame at 1x (see "Slower GPUs and handhelds" below).
- **Frame pacing and performance (SDK patches 0025-0028)** - fewer stalls between the game, the GPU
  thread and the GPU. Each fix can be turned off on its own (restart needed):
  - 0025 `ao2dc_separate_guest_interrupt_lock`: the game's "interrupts disabled" sections (around
    every job-system atomic) use their own lock instead of the process-wide one the GPU thread needs.
  - 0026 `ao2dc_defer_fence_writes`, `ao2dc_flush_memexport_when_idle`: GPU fence writes wait in a
    queue behind pending memexport results instead of stalling the GPU thread at every fence.
  - 0027 `ao2dc_async_occlusion_queries` (D3D12): sun-flare occlusion results are delivered when the
    GPU has finished them instead of the GPU thread waiting for the GPU at every query.
  - 0028 `ao2dc_memexport_wait_newest_only`: when memexport results are needed, wait only for the
    GPU work that holds them, not for all queued GPU work.

  Measured on one PC (RX 7700 XT), Mission 7 at 2x resolution scale, 60 FPS mode, `readback_resolve
  = "fast"`, same build with the fixes on and off: D3D12 42.2 -> 49.8 FPS average, frames over 25 ms
  1513 -> 326 in 130 s; Vulkan 38.4 -> 40.6 FPS (before patch 0029, below). Those runs had a busy browser in the background;
  on a quiet system the same fixes measured about 59 FPS on D3D12. 30 FPS mode is unchanged (30.0).
  This improves frame pacing and performance; it does **not** give a locked 60 FPS (see the next
  item).
- **Known issue: frame-time spikes at 60 FPS** - heavy scenes (explosions, smoke, Mission 7 at 2x)
  still have frames over 20 ms (several percent of frames) and the average stays a little under 60.
  The GPU itself is not the limit (about 12-14 ms of GPU work per frame on D3D12, never over 16.7 ms
  measured); the GPU thread's CPU work and its waits for queued GPU work happen one after the other.
  Fixing that needs a larger change to how GPU work is submitted and waited for; not done yet.
- **Vulkan resolve readback filter (SDK patch 0029)** - the optional Vulkan backend now honours
  `readback_resolve_formats` and `readback_resolve_small_bytes` like D3D12 (before, it read every
  resolve back to the CPU). A resolve is read back only if its format is in the list, or it is no
  larger than `readback_resolve_small_bytes` (default 16384 bytes); the others stay on the GPU. An
  empty list reads back everything. The filter does not depend on `readback_resolve`, which only
  sets how a wanted readback waits: `"full"` waits for the GPU at the resolve, `"fast"`/`"some"`
  use the previous frame's copy, `"none"` reads nothing back. The shipped values (`"full"`, `"38"`)
  are unchanged; D3D12 code is untouched. To turn the filter off: `readback_resolve_formats = ""`.

  Measured on one PC (RX 7700 XT), same build with only `readback_resolve_formats` changed
  (`"38"` vs `""`), Mission 7 at 2x, 60 FPS mode, background CPU load 1-4 %, steady gameplay
  (last 100 s of scripted play; loading excluded), two runs each:

  | Vulkan | filter | average FPS | frames over 20 ms | frames over 25 ms |
  |---|---|---|---|---|
  | `fast` | on | 59.7 / 58.7 | 22 / 40 | 16 / 13 |
  | `fast` | off | 45.6 / 46.0 | 4764 / 4061 | 478 / 1138 |
  | `full` | on | 52.8 / 53.0 | 1982 / 2039 | 22 / 26 |
  | `full` | off | 31.2 / 30.8 | 4059 / 4001 | 4059 / 4001 |

  (Frame counts are per run of about 105-130 s.) A third, traced run per case: the filter cut
  readbacks from about 62 to 13 per frame (79 % skipped). With `full`, the time spent waiting for the
  GPU at readbacks fell from 23.8 to 13.4 ms per frame and p99 from 37.6 to 22.7 ms; with `fast`
  that wait is near zero either way (0.03 ms per frame), so the gain there (p99 25.9 -> 19.6 ms,
  frames over 20 ms 59.7 % -> 0.5 %) comes from the per-readback copy work. The filter is the
  cause of the Vulkan gap in these scenes: with it, release Vulkan matches the development build
  (58.7 / 58.6 FPS fast, 51.7 full) and D3D12 in the same session (58.0 / 57.6 FPS fast). Smoke,
  sun, lighting and exposure looked the same with the filter on and off in screenshots. With
  `full`, about 10 % of frames still take over 20 ms (see the known issue above).
- **Vulkan: stripes and 32-pixel blocks fixed (SDK patch 0030)** - two D3D12 fixes listed above
  were missing from the optional Vulkan backend, so on Vulkan 3D scenes showed lighter and darker
  horizontal bands and 32-pixel blocks. Vulkan now also replaces the striped ambient occlusion
  (`ao2dc_disable_ssao`) and keeps the GPU's newer copy after a delayed readback. D3D12 code is
  untouched. Checked on one PC (RX 7700 XT): the Mission 1 intro on Vulkan no longer shows the
  blocks.
- **FSR upscaling (optional)** - AMD FidelityFX Super Resolution 1 for the final image. The default is
  still the plain bilinear scaling. Turn it on with `present_effect = "fsr"` in `settings/hardware.toml`
  (a restart is needed); `present_effect = "bilinear"` turns it off again. `build_from_dump.bat` builds
  with FidelityFX by default and CMake downloads the FidelityFX SDK from GitHub while it configures, so the
  first configure needs an internet connection. To build without it, run `set AO2DC_FSR=0` in the Command
  Prompt before the script (then keep `present_effect` at `bilinear`; FSR is not available
  without FidelityFX). FSR only helps when the window is larger than the game's 1280x720 picture. Measured on one
  PC (RX 7700 XT, 1920x1080 window): no visible frame-time cost at 30 FPS, and a sharper picture than bilinear. Only
  `fsr` was tested here; `cas`, `fsr2` and `fsr3` are not tested and not supported by this project.
- **Slower GPUs and handhelds (measured, not guaranteed)** - the one setting that helped on a very weak
  GPU (a Ryzen integrated GPU with about 2 compute units, Chapter 41) is `readback_resolve = "fast"` in
  `settings/hardware.toml`: 13.4 to 15.5 FPS. The other values from the shipped file (`readback_resolve_formats`,
  `readback_memexport_fast`) must stay, and the file must be valid: since SDK patch 0019 "Save to config" in the
  `F4` window escapes Windows paths, but an older save could have left a broken file that the game ignores
  as a whole. Things that did not help there: anisotropic filtering off, a lower window size, `readback_resolve = "none"`
  (the picture goes almost black because the auto-exposure needs the readbacks). The game always renders at 1280x720,
  so `video_mode_width/height` do not lower the load. On that GPU about 68 ms of GPU work per frame is spread
  over many passes (the main scene about 22 ms, a half-resolution particle pass about 8 ms); no single pass could be
  cut for a large gain. CPU: with the game limited to 8 logical processors it ran 30 FPS smoothly (a Steam Deck has 8)
  and 60 FPS at about 59; with 4 it holds about 30 FPS with frame-time spikes; with 2 it runs at about 7 FPS, even in the
  menus. The CPU tests ran on a fast desktop core, so a real handheld may do worse.
- **Save Manager** (`F6`) - a full-window screen, separate from `F4`: back up saved progress, restore
  a backup (confirmed, applied at the next start before any save is opened, with a recovery backup
  first) and import the saves of an older release. Backups live in
  `Saved Games\BrewSparrow\ArmyOfTwoTDC\Backups`, shared by all release folders. Details:
  `docs/SAVE_MANAGER.md`. Split-screen Player 2 can sign in a separate local profile there, so their
  progress is saved apart from Player 1's (SDK patch 0031).
- **Split-screen fixes** - the first controller to press START at the title screen is Player 1
  (SDK patch 0032, `start_claims_player_one = false` turns it off). With `readback_resolve = "fast"`
  each view gets its own previous-frame lighting tiles, which removes black blocks and blocky fire
  and smoke in split-screen (SDK patch 0033, `ao2dc_readback_per_occurrence`); the shipped
  `full` readback was not affected. Vulkan: sun flares are hidden behind rock again (same patch).
  The customization menu no longer crashes for Player 1 after Player 2 changed items
  (`src/main_hooks/customize_slot_guard.cpp`, Title Update 1 build only).
- **Fewer slow frames in combat: texture memory is reused (SDK patch 0034, D3D12 only)** - the
  video memory of textures the game drops is kept (up to 256 MB) and reused, instead of being freed
  and allocated again. Measured on one PC (RX 7700 XT), Mission 7, 1x, hand-played: frames over
  20 ms fell from about 10 % to 2 %; at 2x, frames over 25 ms roughly halved. It does not lock heavy
  fights to 60 FPS. `ao2dc_texture_pool_mb = 0` in `settings/hardware.toml` turns it off. Not tested in split-screen.
- **2x resolution: lines, dark boxes and broken smoke fixed (SDK patch 0035, D3D12 only)** - at
  `resolution_scale = 2` there were thin vertical lines across the screen, dark squares and bands on
  lit walls, blocky smoke, and square holes in smoke along rooftops. Checked by eye in Mission 7 on
  one PC (RX 7700 XT); not checked over a whole campaign, in split-screen or at 3x and higher. The
  fixes are on by default; `settings/hardware.toml` can turn each off:
  `ao2dc_snorm16_blend_fix` (blocky smoke, also active at 1x), `ao2dc_fix_scaled_copy_edges` and
  `ao2dc_fix_scaled_tile_seams` (lines), `ao2dc_fix_scaled_pixel_memexport` (dark squares),
  `ao2dc_fix_scaled_smoke_tiles` (smoke holes), each `= false`. Vulkan does not have them.
- **Higher and steadier frame rate: copy on first read (SDK patch 0036, D3D12, `full` readback)** -
  instead of waiting for the graphics card each time the game asks for a rendered result back, the
  copy is waited for only when the game actually reads it (after Xenia Canary). Measured on one PC
  (RX 7700 XT): Mission 7 at 1x, frames over 20 ms fell from 5.6 % to 0.8 %; the Prologue at 2x went
  from about 41 FPS to mostly 60. 2x can still stutter in fights. `ao2dc_readback_on_access = false`
  in `settings/hardware.toml` turns it off; do that if the game freezes: two unexplained freezes were
  seen in early test runs with it. Not tested in split-screen.
- **Known limitation: stair-stepped fire and smoke edges** - some fire, smoke and explosions show
  stair-stepped edges where they meet walls. Observed on both renderers and across fast/full
  readback and RTV/ROV. Low-resolution effects are a suspected cause; original Xbox 360 appearance
  has not been verified.
- **Known issue: Chapter 6 barrier in split-screen** - in "Baptism by Fire", when one player is
  far behind, the barrier may not let the players through; reaching it together works. Tracked
  separately; not investigated yet.
- **Stale texture guard** - Chapter 35 (Narco Hell, Rooftop Rampage) used to stop with "Call to invalid or unregistered function at guest address 0x1A200154": a render job bound a texture object that had already been freed. `src/main_hooks/stale_bind_guard.cpp` treats such an object as "no texture" (the engine's default) instead of calling through it; live objects are untouched. Logged as "Stale texture bound" (first few, then powers of two). `ao2dc_guard_stale_bind = false` turns it off. Title Update 1 build only.
- **Null filesystem device guard** - in Chapter 18 (Last Resort, Room Service) a job sometimes crashed with a read of guest address 0x0000000A: a sound request (a music file) was set up with a path buffer whose contents had been reused, so the device lookup returned nothing and the code read through it. `src/main_hooks/fs_device_diag.cpp` drops that request instead of crashing (logged as "Filesystem request with no device dropped"). `ao2dc_test_null_fs_device = true` forces the case for music requests to test it. Title Update 1 build only.
- **Emitter buffer guard** - the cause of the Chapter 18 bad music path above (a corrupt `fb:<guid>,...` stream path, "BAD AT ENQUEUE", "no device"). A sound emitter builds the request text in its own 512-byte scratch buffer, a sound instance keeps a raw pointer to it, and the emitter's destructor (`sub_82E55868`) can free the buffer before the instance's next update (`sub_82E385F8`) copies the text; the allocator's free-list link then overwrites the first bytes of the path. `src/main_hooks/emitter_buffer_guard.cpp` delays that one free (hook at 0x82E558DC in `config/ao4_main_functions_tu1.toml`): buffers wait in a queue and are really freed after at least 64 later destructions and 250 ms (or 256 destructions in a burst, logged as "held only"), so nothing leaks. `ao2dc_guard_emitter_buffer = false` turns it off; the null filesystem device guard stays as a backstop. Title Update 1 build only. Checked with the same build and only this setting changed, 25 runs each: 0 corrupt with the guard, 5 corrupt without it; 0 corrupt in 16 more runs with diagnostics off (Chapter 18 x11, Chapter 35 x2, Chapter 18 at 60 FPS x3), normal quit flushes the log, 30 FPS gameplay stays at 30.00 FPS with game time equal to wall time. Not proven: why the destructor runs before the update only in some runs. Troubleshooting: `ao2dc_diag_fs_requests = true` logs the request text, the buffer's free and whether the update read a guard-held buffer.
- **Frame-time diagnostics** - the log line "Perf frames" (every 5 s) gives p50/p95/p99/max of the real per-swap frame times, counts over 36.7/40/50 ms and the time spent waiting for resolve readbacks. `ao2dc_frame_trace = <file>` writes one line per swap (swap, host time, frame time, when the guest called VdSwap, delay until the GPU thread reached it, readback and memexport waits, GPU-thread idle time) for percentile analysis. Optional speed-up to test visually: `readback_resolve_formats = "37,38"` and `readback_resolve_small_bytes = 0` read back 4 resolves per frame instead of 13 (about 3.3 ms less GPU-thread waiting per frame); it is not the default because the black-line fix has not been re-checked with it.
- **FPS counter** - "Show FPS counter" in the `F4` window (Display tab).
- **Kernel fixes** - stale dispatch objects in reused memory (crash on `KeSetEvent`), instant
  storage-device selection.
- **Crash report** - a crash writes the faulting call stack, with recompiled function names, to
  `logs/crash.txt` next to the executable.

## Requirements

- Windows 10/11, a Direct3D 12 GPU with rasterizer-ordered views (any recent AMD/NVIDIA/Intel)
- Only for the optional Vulkan renderer: a GPU driver with Vulkan support (nothing extra is needed
  to build it; its sources come with the SDK)
- CMake 3.25+
- Git (SDK submodule + patches)
- Ninja
- Clang / LLVM (`winget install LLVM.LLVM`), plus the Visual Studio 2022 Build Tools (C++
  workload) for the Windows SDK and linker environment
- About 16 GB of free RAM for the code generation step
- ABGX360 to dump the Xbox 360 disc, or
  [extract-xiso](https://github.com/XboxDev/extract-xiso) to unpack an existing ISO
- Your own legally owned copy of *Army of Two: The Devil's Cartel* (Xbox 360)

## Getting the SDK

The ReXGlue SDK is pinned as a git submodule in `thirdparty/rexglue-sdk` and built together with
the game:

```
git clone --recursive <this repo>
# or, in an existing clone:
git submodule update --init --recursive
```

**Known issue:** this repository declares the submodule in `.gitmodules` but does not yet record
which SDK revision it uses, so the two commands above do not fetch the SDK. Until that is fixed,
use the build kit `Ao2TDC-win64.zip` from the Releases page, which contains the SDK (see
`BUILDING.md`).

Local SDK fixes live in `thirdparty/patches/` and are applied to the submodule at configure time
by `cmake/apply_sdk_patches.cmake` (idempotent; the submodule's commit is never changed).

## Getting the game data

1. Dump the Xbox 360 disc with ABGX360 (verify it against the values below) or extract an
   existing ISO with extract-xiso, which unpacks the disc's file tree.
2. Copy the extracted contents directly into `assets/`, so `default.xex` sits at
   `assets/default.xex` alongside the rest of the disc's files (`$SystemUpdate/`, `Content/`,
   `Data/`, `Movies/`, `AO4.Main.xex`, `AO4.Splash.xex`, `Engine.BuildInfo.xex`, `NxeArt`).
   Some tools extract it as `Default.xex`; either spelling works on Windows.
3. `assets/` is gitignored (`assets/*` in `.gitignore`, with `assets/README.md` as the only
   tracked file) - nothing from the disc is, or should be, committed to this repo.

The game files are never copied into the build output either: the recompiler reads the three
XEX files from `assets/` at build time, and the game reads its data from `assets/` at run time.

Target retail release (verify your dump matches):

| Field     | Value       |
|-----------|-------------|
| Title ID  | `454109AB`  |
| Media ID  | `60F8EF51`  |
| Version   | `0.0.0.11` (disc 1/1, no title update) |

| File                   | SHA-1                                      |
|------------------------|--------------------------------------------|
| `default.xex`          | `b7f987b19a6f392d6c74b65444bd4b3e4eb8d924` |
| `AO4.Main.xex`         | `64da993ea47798252dd580c8625afac45b64df27` |
| `Engine.BuildInfo.xex` | `3ad0e5f5913d68c927a67439e833538e613b0558` |

`default.xex`, `AO4.Main.xex` and `Engine.BuildInfo.xex` all carry the Title ID, Media ID and
version above. The build also prints them for every XEX it recompiles. Check the hashes with
`certutil -hashfile assets\AO4.Main.xex SHA1` (Windows) or `sha1sum assets/*.xex`.

### Title Update 1 and DLC

**Required:** Title Update 1. Put it (`TU_12K22DB_000001C000000.000000000008B`, from your console) in
`title_update/` before building. The build stops with an error when it is missing or is a different
update; only Title Update 1 (version 0.0.1.11) is supported. The update is not part of the disc dump
and stays out of `assets/`.

**Optional:** DLC packages (Hitmakers Pack, Online Pass and Overkill Edition content) in `dlc/`. Avatar
items are not supported and online features do not work. [BUILDING.md](BUILDING.md) has the details.
Neither folder is tracked or released.

## Building

Put your dump in `assets/` (above) and run **`build_from_dump.bat`**. It checks the files and
their SHA-256 hashes, finds the toolchain, recompiles the game and compiles the project. Your dump
is never modified. **[BUILDING.md](BUILDING.md)** has the prerequisites, exact Windows 11 steps,
the equivalent manual commands and troubleshooting.

**Setup video:** [Building AO2DC-Recomp from your own dump](https://youtu.be/8CrIisg1oZI?si=zlWD-YZn9HyFYvos)

## Running

Run `out/build/win-amd64-release/ArmyOfTwoTDC X360 Recomp.exe`. Saves, the shader cache and logs stay inside the
project (`user/`, `cache/`, `out/build/.../logs/`).

Default controls: WASD move, mouse look, LMB fire, RMB aim, Shift dash, Space/Enter A, Backspace/F
B, R/E X, Q Y, G LB, V RB, Esc Start, Tab Back, 1-4 or arrows D-pad. Press `F4` for settings;
Alt+Tab releases the mouse.

## Settings

`settings/hardware.toml` holds the runtime settings (graphics, input, the game-specific fixes).
The `F4` window edits and saves the same file. The output scaling is `present_effect`: `bilinear`
(default) or `fsr` (see "FSR upscaling" above).

## Legal

This project does not include any part of the game. Army of Two is a trademark of Electronic
Arts Inc. This project is not affiliated with or endorsed by Electronic Arts.
