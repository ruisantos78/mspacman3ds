# 🕹️ MS PAC-MAN 3DS — Nintendo 3DS & WebAssembly Edition

A unified C++17 **voxel** port of **Ms. Pac-Man** targeting both **Nintendo 3DS** (native PICA200/citro3d + citro2d + NDSP) and the **Web** (WebAssembly + WebGL2 + Web Audio API) from a single shared codebase. The camera follows Ms Pac-Man in close third person as you steer her through the classic maze: eat every dot, grab power pellets to turn the tables on Blinky, Pinky, Inky and Clyde, and clear all 4 racks.

**[▶ Play Online (WebAssembly)](https://ruisantos78.github.io/mspacman3ds/)**

---

## ⚖️ Legal Notice — Fan Work, Non-Commercial

> **Ms. Pac-Man** and all related trademarks are the exclusive property of **Bandai Namco Entertainment Inc.** This project is an independent fan recreation for educational/hobbyist purposes only. It is not affiliated with or endorsed by Bandai Namco.

- No original assets were copied. Voxel art and audio are procedurally generated; the HOME icon/banner were AI-generated (see `docs/lemonade-src/PROVENANCE.txt`).
- Strictly non-commercial.

---

## 📸 Nintendo 3DS Screenshots

Real-hardware captures running on Nintendo 3DS:

### Top Screen (3D Gameplay)

| Maze Corridor | Ghost House & Ghosts |
|:-------------:|:--------------------:|
| ![Ms Pac-Man navigating the voxel maze corridor](docs/screenshots/3ds-maze-corridor.png) | ![Ms Pac-Man approaching Blinky, Inky, Pinky and Clyde near the ghost house](docs/screenshots/3ds-ghost-house.png) |

### Bottom Screen (Menus)

| Main Menu | Pause Menu |
|:---------:|:----------:|
| ![Interactive main menu on the bottom screen](docs/screenshots/3ds-main-menu.png) | ![Interactive pause menu on the bottom screen](docs/screenshots/3ds-pause-menu.png) |

---

## ✨ Features

- **Single shared C++17 engine**: maze rules, ghost AI, voxel models, chase-camera 3D scene renderer, and procedural audio synthesis compile identically for Nintendo 3DS and WebAssembly
- **Close third-person voxel maze** with a smoothed chase camera, distance fog, corner pillars, and a rounded voxel Ms Pac-Man (cubes as pixels, pink bow on top)
- **Authentic gameplay**: camera-relative steering (Up = forward, Down = turn around, Left/Right = 90° turns) with buffered turns, tunnel wrap, ghost-house with staggered releases, scatter/chase waves, 4 distinct ghost personalities, frightened mode with 200→400→800→1600 chain, eyes returning home, bonus fruit (cherry/strawberry/orange/apple by rack), extra life at 10,000
- **4 racks** (mazes): rack 1 is transcribed from the classic arcade screenshot layout; racks 2–4 are validated variants. Every rack is BFS-checked for pellet reachability and **zero dead ends**. See `scripts/generate_map_data.py`
- **Live HUD & full maze minimap**: score, record, level/rack, dots left, lives icons, frightened timer bar (flashes under 2s), fruit/ghost popups, READY!/CAUGHT!/LEVEL CLEAR! announcements, and a full 2D minimap of the maze
- **Nintendo 3DS extras**: stereoscopic 3D slider support, citro2d bottom-screen touch menus, persistent high score at `sdmc:/3ds/mspacman3ds/highscore.bin`
- **Web extras**: WebGL2 renderer matching the PICA200 vertex shader, looping Web Audio frightened music with dynamic tempo ramp, Desktop/Mobile Touch 4-way D-Pad/Xbox Gamepad support, optional CRT scanlines, Camera Bob comfort toggle, fullscreen toggle, and `localStorage` persistence
- **Bilingual PT/EN** UI

## 🎮 Controls

### Nintendo 3DS

| Input | Action |
|-------|--------|
| D-Pad / Circle Pad | Steer relative to the camera: **Up** = forward, **Down** = turn around, **Left/Right** = turn 90° (buffered at intersections) |
| A | Confirm in menus |
| B | Back in menus |
| Y | Toggle minimap |
| START | Pause / resume |
| SELECT | Mute / unmute |
| 3D Slider | Stereoscopic 3D depth |
| Touch | Menu buttons |

### Web (Desktop, Mobile & Xbox Gamepad)

| Action | Keyboard | Mobile Touch | Xbox / Gamepad |
|--------|----------|--------------|----------------|
| Forward / Reverse | `W`/`S` or `↑`/`↓` | D-Pad `▲`/`▼` | Left Stick / D-Pad Up/Down |
| Turn 90° Left / Right | `A`/`D` or `←`/`→` | D-Pad `◀`/`▶` | Left Stick / D-Pad Left/Right |
| Pause / Resume | `P` or `Esc` | `II` button | `Start` |
| Toggle Minimap | `M` or `Y` | Options menu | `Y` or `Back/Select` |
| Mute / Unmute | `L` | Options menu | Options menu |
| Menu Confirm / Back | `Enter`/`Space`, `Esc` | Tap | `A` / `B` |

## 📈 Scoring

| Item | Points |
|------|--------|
| Dot | 10 |
| Power pellet | 50 |
| Ghost chain | 200 / 400 / 800 / 1600 |
| Fruit (racks 1–4) | 100 / 300 / 500 / 700 |
| Extra life | at 10,000 points |

Fruit appears on the lower corridor (row 23) after 70 and 170 dots eaten on each rack — grab it before it drifts away!

## 🚀 Build & Run

### Nintendo 3DS

```bash
make        # or: make 3ds
```

Prerequisites: devkitPro, devkitARM, libctru, citro3d, citro2d, picasso, tex3ds, 3dsxtool, bin2s, makerom, bannertool

Outputs: `output/mspacman3ds.3dsx`, `.3ds`, `.cia` (TitleID `00040000050F3E00`, ProductCode `CTR-P-MSP3`)

### WebAssembly (Browser)

```bash
make web    # builds web/dist/ (requires Emscripten / em++)
make run    # builds and serves locally at http://localhost:8080 (override with WEB_PORT=...)
```

No `devkitARM` installation is required for `make web` or `make run`.

### Asset Generators

Regenerate maze data with `python3 scripts/generate_map_data.py` (validates every rack), the banner sound with `python3 scripts/generate_banner_wav.py`.

## 📁 Structure

```
source/   Shared C++17 engine (world, ghost AI, player, models, voxel_mesh, map_data,
          gfx_math, gfx_backend, scene_renderer, audio_synth) + 3DS frontend (main, renderer3d, hud2d, audio)
web/      WebAssembly backend (gfx_webgl2, audio_web, main_web) + HTML/CSS/JS arcade frontend
.github/  GitHub Pages workflow for the WebAssembly build
scripts/  Maze generator + banner.wav synth
meta/     HOME icon (48x48), banner (256x128) and banner audio — original Ms Pac-Man assets
docs/     Lemonade asset provenance + sources, and real-hardware 3DS screenshots (docs/screenshots/)
```

See `AGENTS.md` for technical architecture and `TODO.md` for the development log.
