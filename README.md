# 🕹️ MS PAC-MAN 3D — Nintendo 3DS Edition

A native C++17 **voxel** port of **Ms. Pac-Man** for Nintendo 3DS, built on the Pitfall 3DS engine architecture (PICA200/citro3d top screen, citro2d bottom screen, procedural NDSP audio). The camera follows Ms Pac-Man in close third person as you steer her through the classic maze: eat every dot, grab power pellets to turn the tables on Blinky, Pinky, Inky and Clyde, and clear all 4 racks.

---

## ⚖️ Legal Notice — Fan Work, Non-Commercial

> **Ms. Pac-Man** and all related trademarks are the exclusive property of **Bandai Namco Entertainment Inc.** This project is an independent fan recreation for educational/hobbyist purposes only. It is not affiliated with or endorsed by Bandai Namco.

- No original assets were copied. Voxel art and audio are procedurally generated; the HOME icon/banner were AI-generated (see `docs/lemonade-src/PROVENANCE.txt`).
- Strictly non-commercial.

---

## ✨ Features

- **Close third-person voxel maze** on the top screen (400×240) with a smoothed chase camera, stereoscopic 3D slider support, distance fog, and a rounded voxel Ms Pac-Man (cubes as pixels, pink bow on top)
- **Authentic gameplay**: camera-relative steering (Up = forward, Down = turn around, Left/Right = 90° turns) with buffered turns, tunnel wrap, ghost-house with staggered releases, scatter/chase waves, 4 distinct ghost personalities, frightened mode with 200→400→800→1600 chain, eyes returning home, bonus fruit (cherry/strawberry/orange/apple by rack), extra life at 10,000
- **4 racks** (mazes): rack 1 is transcribed from the classic arcade screenshot layout; racks 2–4 are validated variants. Every rack is BFS-checked for pellet reachability and **zero dead ends**. See `scripts/generate_map_data.py`
- **Bottom-screen HUD** (320×240): score, record, level/rack, dots left, lives icons, frightened timer bar, fruit/ghost popups, READY!/LEVEL CLEAR! announcements, and a full **minimap** of the maze with player/ghosts/fruit
- **Bilingual PT/EN** menus with touch support
- **Procedural NDSP audio**: waka-waka, power siren, ghost eaten, death, extra life, fruit, start and level-clear jingles
- **Persistent high score** at `sdmc:/3ds/mspacman3ds/highscore.bin`

## 🎮 Controls

| Input | Action |
|-------|--------|
| D-Pad / Circle Pad | Steer relative to the camera: **Up** = forward, **Down** = turn around, **Left/Right** = turn 90° (tap once per turn; turns are buffered at intersections) |
| A | Confirm in menus |
| B | Back in menus |
| Y | Toggle minimap |
| START | Pause / resume |
| SELECT | Mute / unmute |
| 3D Slider | Stereoscopic 3D depth |
| Touch | Menu buttons |

## 📈 Scoring

| Item | Points |
|------|--------|
| Dot | 10 |
| Power pellet | 50 |
| Ghost chain | 200 / 400 / 800 / 1600 |
| Fruit (racks 1–4) | 100 / 300 / 500 / 700 |
| Extra life | at 10,000 points |

Fruit appears on the lower corridor (row 23) after 70 and 170 dots eaten on each rack — grab it before it drifts away!

## 🚀 Build

```bash
make
```

Prerequisites: devkitPro, devkitARM, libctru, citro3d, citro2d, picasso, tex3ds, 3dsxtool, bin2s, makerom, bannertool

Outputs: `output/mspacman3ds.3dsx`, `.3ds`, `.cia` (TitleID `00040000050F3E00`, ProductCode `CTR-P-MSP3`)

Regenerate maze data with `python3 scripts/generate_map_data.py` (validates every rack), the banner sound with `python3 scripts/generate_banner_wav.py`.

## 📁 Structure

```
source/   C++17 game (main, world/ghosts AI, player, models, renderer3d, hud2d, audio, voxel_mesh, map_data)
scripts/  Maze generator + banner.wav synth
meta/     HOME icon (48x48), banner (256x128) and banner audio — original Ms Pac-Man assets
docs/     Lemonade asset provenance + sources
```

See `AGENTS.md` for technical architecture and `TODO.md` for the development log.
