# AGENTS.md — Ms Pac-Man 3DS

## Overview
Unified C++17 close-third-person voxel Ms. Pac-Man targeting **Nintendo 3DS** (citro3d top screen, citro2d bottom screen, PICA200 vertex shader, procedural NDSP audio, zero dynamic allocations in `aptMainLoop`) and **WebAssembly** (WebGL2, Web Audio API, Keyboard/Touch/Gamepad frontend) from one shared engine.

**TitleID:** 0x00040000050F3E00
**ProductCode:** CTR-P-MSP3
**High Score (3DS):** sdmc:/3ds/mspacman3ds/highscore.bin
**High Score (Web):** `localStorage` (`mspacman3ds_web_settings_v1`)

## Gameplay model
- Maze is a 28×31 tile grid (`scripts/generate_map_data.py` generates `source/map_data.hpp` and BFS-validates each rack: all pellets reachable, 4 power pellets, ghost house + tunnel intact).
- Rack 1 = layout transcribed from the classic arcade screenshot (tile-decoded); racks 2–4 = validated variants. All racks: zero dead ends.
- Player/ghosts move on the grid in metres (CELL = 3.0). Player uses continuous position with tile-centre turn decisions + buffered `wantDir`; steering is **camera-relative and edge-triggered** (Up = facing, Down = reverse of facing, Left/Right = ±90° from facing). Ghosts use tile-step movement with scatter/chase waves, per-ghost targeting, frightened randomness, eyes-return and scripted pen exit/enter.
- Camera: close third-person chase cam (`ChaseCamera` in `source/scene_renderer.hpp`, smoothed eye 5m behind + 3.4m above the player, fixed downward pitch 0.343 rad, pitch-first/RotateX→RotateY→Translate composition). Ms Pac-Man is a rounded fine-grid voxel sphere with mouth wedge and bow.
- Tunnel row (14) wraps horizontally for player and ghosts.
- Fog constants on both 3DS and WebGL2: `fogStart = 20.0f`, `invFogRange = 1.0f / 55.0f`, `nearZ = 0.15f`, `farZ = 140.0f`.

## Invariants (from Pitfall 3DS, real-hardware verified)
- Graphics init order on 3DS: `gfxInitDefault(); gfxSet3D(true); C3D_Init(...*4); C2D_Init(...);`
- Bottom-screen citro2d: `C2D_TargetClear` → `C2D_Prepare()` → `C2D_SceneBegin()` → draws → `C2D_Flush()`. The 3D backend restores shader/TexEnv state at the start of every eye pass (`restore3DState()`).
- Stereoscopic rendering uses `Mtx_PerspStereoTilt` + `C3D_FrameSplit(0)` between eyes with a shared `ChaseCamera` eye point updated once per frame in `renderTopScreen`.
- No dynamic allocations inside `aptMainLoop()`: all VBOs are `linearAlloc` at init (via `allocMeshVerts`/`freeMeshVerts` in `voxel_mesh.cpp`), all game pools are fixed arrays.
- Header dependency rule in `Makefile`: always run `make clean && make 3ds` after any header/struct layout change.
- `include $(DEVKITARM)/3ds_rules` is guarded with `ifneq ($(wildcard $(DEVKITARM)/3ds_rules),)` so `make web` works in CI without devkitARM.
- Bilingual UI (PT/EN) on both 3DS (`Settings.lang`) and Web.

## Build
- `make` / `make 3ds` → `output/mspacman3ds.3dsx` / `.3ds` / `.cia`
- `make web` → `web/dist/` (`mspacman3ds.js`, `mspacman3ds.wasm`, `index.html`, `style.css`, `app.js`, `favicon.svg`)
- `make run` → builds `web/dist/` and serves locally via Python HTTP server on `WEB_PORT` (default `8080`)

## Modules
### Shared core (`source/`)
- `types.hpp` — constants, directions, InputState, phases
- `map_data.hpp` — generated mazes (do not edit; run the generator script)
- `voxel_mesh.hpp/.cpp` — face-culled voxel builder + primitives (`linearAlloc` on `__3DS__`, `malloc` on Web)
- `models.hpp/.cpp` — voxel Pac-Man, ghosts, pellets, fruit, wall cube
- `world.hpp/.cpp` — maze state, pellets, ghost AI, fruit, phases (READY/PLAYING/DYING/LEVEL_CLEAR)
- `player.hpp/.cpp` — cardinal steering, collection, collisions, camera yaw smoothing
- `gfx_math.hpp` — cross-platform 4×4 matrix wrapper (`C3D_Mtx` on 3DS, column-major `GfxMtx` on Web)
- `gfx_backend.hpp` — thin GPU interface shared by citro3d and WebGL2
- `scene_renderer.hpp/.cpp` — shared `ChaseCamera` and scene rendering (`renderMaze`, `renderPacMan`, `renderGhosts`, `renderGhostEyes`)
- `audio_synth.hpp` — shared procedural PCM synthesis for all 11 SFX and the 2-second looping frightened theme

### Nintendo 3DS frontend (`source/`)
- `main.cpp` — init order, input, state machine (menu/options/playing/paused/gameover), high-score persistence
- `renderer3d.hpp/.cpp` — citro3d `GfxBackend` + dual-eye `Renderer3D::renderTopScreen`
- `hud2d.hpp/.cpp` — citro2d HUD + minimap + bilingual touch menus
- `audio.hpp/.cpp` — 8-channel NDSP playback (channels 0–6 SFX, channel 7 frightened loop)
- `vshader.v.pica` — PICA200 vertex shader (MVP, Lambert, tint, fog)

### WebAssembly frontend (`web/`)
- `gfx_webgl2.cpp` — WebGL2 `GfxBackend` implementing a `#version 300 es` shader matching `vshader.v.pica`
- `audio_web.cpp` — Web Audio API playback (11 SFX + dynamic-rate looping frightened music)
- `main_web.cpp` — `extern "C" EMSCRIPTEN_KEEPALIVE` bridge (`web_*` API + JSON HUD/maze snapshot)
- `index.html`, `style.css`, `app.js`, `favicon.svg` — retro neon arcade UI, Keyboard + 4-way Touch D-Pad + Xbox Gamepad, live 2D maze minimap, Camera Bob & CRT toggles

## Assets
- `meta/icon.png` (48×48), `meta/banner.png` (256×128): generated via Lemonade (`Flux-2-Klein-4B-TheNoise`, seeds 101/202), resized with ffmpeg. Provenance in `docs/lemonade-src/PROVENANCE.txt`, sources in `docs/lemonade-src/`.
- `meta/banner.wav`: original chiptune from `scripts/generate_banner_wav.py`.
