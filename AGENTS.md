# AGENTS.md — Ms Pac-Man 3DS

## Overview
Close-third-person voxel Ms. Pac-Man for Nintendo 3DS. Engine architecture follows Pitfall 3DS (citro3d top screen, citro2d bottom screen, PICA200 vertex shader, procedural NDSP audio, zero dynamic allocations in `aptMainLoop`).

**TitleID:** 0x00040000050F3E00
**ProductCode:** CTR-P-MSP3
**High Score:** sdmc:/3ds/mspacman3ds/highscore.bin

## Gameplay model
- Maze is a 28×31 tile grid (`scripts/generate_map_data.py` generates `source/map_data.hpp` and BFS-validates each rack: all pellets reachable, 4 power pellets, ghost house + tunnel intact).
- Rack 1 = layout transcribed from the classic arcade screenshot (tile-decoded); racks 2–4 = validated variants. All racks: zero dead ends.
- Player/ghosts move on the grid in metres (CELL = 3.0). Player uses continuous position with tile-centre turn decisions + buffered `wantDir`; steering is **camera-relative and edge-triggered** (Up = facing, Down = reverse of facing, Left/Right = ±90° from facing). Ghosts use tile-step movement with scatter/chase waves, per-ghost targeting, frightened randomness, eyes-return and scripted pen exit/enter.
- Camera: close third-person chase cam (smoothed eye 5m behind + 3.4m above the player, fixed downward pitch, pitch-first/RotateX→RotateY→Translate composition like Pitfall). Ms Pac-Man is a rounded fine-grid voxel sphere with mouth wedge and bow.
- Tunnel row (14) wraps horizontally for player and ghosts.

## Invariants (from Pitfall 3DS, real-hardware verified)
- Graphics init order: `gfxInitDefault(); gfxSet3D(true); C3D_Init(...*4); C2D_Init(...);`
- Bottom-screen citro2d: `C2D_TargetClear` → `C2D_Prepare()` → `C2D_SceneBegin()` → draws → `C2D_Flush()`. The 3D renderer restores shader/TexEnv state at the start of every eye pass (`restore3DState()`).
- Stereoscopic rendering uses `Mtx_PerspStereoTilt` + `C3D_FrameSplit(0)` between eyes with a shared smoothed chase-camera eye point computed once per frame in `renderTopScreen`.
- No dynamic allocations inside `aptMainLoop()`: all VBOs are `linearAlloc` at init, all game pools are fixed arrays.
- Bilingual UI (PT/EN) via `Settings.lang`.

## Build
`make` → `output/mspacman3ds.3dsx` / `.3ds` / `.cia`

## Modules
- `source/main.cpp` — init order, input, state machine (menu/options/playing/paused/gameover), high-score persistence
- `source/types.hpp` — constants, directions, InputState, phases
- `source/map_data.hpp` — generated mazes (do not edit; run the generator script)
- `source/voxel_mesh.hpp/.cpp` — face-culled voxel builder + primitives (linear RAM)
- `source/models.hpp/.cpp` — voxel Pac-Man, ghosts, pellets, fruit, wall cube
- `source/world.hpp/.cpp` — maze state, pellets, ghost AI, fruit, phases (READY/PLAYING/DYING/LEVEL_CLEAR)
- `source/player.hpp/.cpp` — cardinal steering, collection, collisions, camera yaw smoothing
- `source/renderer3d.hpp/.cpp` — dual-eye citro3d renderer with frustum/distance culling
- `source/hud2d.hpp/.cpp` — citro2d HUD + minimap + bilingual touch menus
- `source/audio.hpp/.cpp` — 8-channel NDSP procedural SFX
- `source/vshader.v.pica` — PICA200 vertex shader (MVP, Lambert, tint, fog)

## Assets
- `meta/icon.png` (48×48), `meta/banner.png` (256×128): generated via Lemonade (`Flux-2-Klein-4B-TheNoise`, seeds 101/202), resized with ffmpeg. Provenance in `docs/lemonade-src/PROVENANCE.txt`, sources in `docs/lemonade-src/`.
- `meta/banner.wav`: original chiptune from `scripts/generate_banner_wav.py`.
