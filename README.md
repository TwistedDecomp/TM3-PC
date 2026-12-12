# TM3-PC

A Linux-first native PC port of *Twisted Metal III*, based on the work in [TM3Decomp](https://github.com/TwistedDecomp/TM3Decomp). The goal is to run the original game on modern computers. This repository contains source code only.

**Current milestone — single-car driving preview.** Start in Hollywood with Warthog, drive with a keyboard or an SDL3 gamepad, and switch between 16 cars and 11 world files. The renderer draws the disc's textured terrain, backgrounds and vehicle models using OpenGL. With a split-track CUE, the preview can play the original CD music.

The preview starts directly in an arena. Menus, opponents, combat, pickups, destructible scenery, sound effects, movies, saves and multiplayer remain unported. Steering, torque, map lighting and collision use data and calculations from the original game. The driving model, chase camera and shadows are provisional. Expect differences on slopes and near walls, occasional clipping, and missing animated objects.

## Build on Linux

Use a C++20 compiler, CMake 3.20 or later, SDL3 3.2 or later, GLM, libepoxy, OpenSSL development files, pkg-config and an OpenGL 3.3 core driver. The commands below use Ninja.

On Arch Linux, install the build dependencies with

```sh
sudo pacman -S --needed base-devel cmake ninja sdl3 glm libepoxy openssl pkgconf
```

From the repository root, run

```sh
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release
cmake --build build
```

The build works without game data, a PlayStation BIOS, PsyQ or a separate decompilation checkout.

## Supply your game files

Use your own copy of **Twisted Metal III, US Rev 1 (v1.1), SCUS-94249**. Keep the dump outside the repository. The program reads it in place and verifies the revision using the SHA-256 of `SCUS_942.49`.

For a split-track dump, keep the CUE sheet and BIN files together, with names matching the CUE. Point `TM3_DATA` at the CUE, replacing the example path with your own.

```sh
export TM3_DATA="$HOME/Games/TM3/Twisted Metal III (v1.1).cue"
./build/tm3 --check
./build/tm3
```

Track 01 contains the game data. The music player uses the separate audio BIN files for tracks 02 through 10 when available. Pass `--no-music` to disable playback. If music is missing, check that the CUE lists each audio track in its own file and that capitalization matches on Linux.

You can also use `--data` to supply a path for a single run. It overrides `TM3_DATA`. These alternatives work without CD music.

| Input | What to supply |
| --- | --- |
| Raw BIN | Track 01, MODE2/2352, starting at sector 0 |
| ISO | An ISO 9660 data track with 2048-byte logical sectors |
| Extracted directory | A directory containing the original files in the layout below |

```text
TM3/
  SCUS_942.49
  CARS/       all 16 .CAR files
  WORLDS/     all 11 .TER files and their matching .IMG files
```

Keep the uppercase disc names and remove ISO version suffixes such as `;1` when extracting. Point the program at the parent of `CARS` and `WORLDS`.

```sh
./build/tm3 --data "$HOME/Games/TM3" --world EGYPT --car SPECTRE
```

Run `./build/tm3 --help` for the full list of car and world names. The names correspond to the filenames on disc. `MENU` loads the menu backdrop as a test world.

## Controls

The first available SDL gamepad is active. You can connect or disconnect it while running. Face buttons are identified by position, with Xbox labels in parentheses.

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Steer | A / D or left / right | Left stick or D-pad |
| Accelerate | W or up | Right trigger or south (A) |
| Reverse | S or down | Left trigger or east (B) |
| Brake | Space | West (X) |
| Move to the next spawn | R | Start |
| Previous / next world | Q / E | Left / right bumper |
| Next car | C | North (Y) |
| Toggle fullscreen | F11 | |
| Quit | Esc | Back / View |

## Development and checks

```sh
ctest --test-dir build --output-on-failure
./build/tm3 --smoke-test
```

The unit tests use synthetic collision geometry and an SDL virtual controller. CTest skips the media check unless you set `TM3_DATA`. The media check loads every world and car, tests spawn points and steps the driving simulation without a display. The smoke test needs game data and an OpenGL context. It renders one hidden frame and checks for errors and a nonuniform image. On a headless Mesa system, try

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./build/tm3 --smoke-test
```

The native code follows [TM3Decomp revision cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59). Useful starting points for continuing the port are listed below.

| PC source | Corresponding TM3Decomp sources |
| --- | --- |
| `src/disc.cpp` | `docs/rev1_build_inputs.sha256`, `src/disc_file_read.c` |
| `src/assets.cpp` | `src/map_rebase.c`, `include/tile_map.h`, `src/prepare_world_image_pack.c`, `src/vehicle_model.c` |
| `src/renderer.cpp` | `src/draw_visible_terrain_tiles.c`, `src/vehicle_draw.c`, `src/map_shade.c` |
| `src/drive.cpp`, `src/input.cpp` | `src/vehicle_spawn.c`, `src/intersect_segment_with_face.c`, `src/vehicle_drive_update.c`, `src/vehicle_input_update.c` |
| `src/music.cpp` | `src/main.c`, `src/cd_audio.c` |

The console sources rely on 32-bit pointers, PsyQ and MIPS instructions. The PC implementation decodes file offsets explicitly, builds GPU meshes, and uses a fixed simulation step. OpenGL is the first graphics backend.

**Keep game data private.** Never commit or attach disc images, tracks, extracted assets, game executables, BIOS files or SDK files to this repository or its releases. The ignore rules cover the usual filenames and local build directories. Review `git diff --cached --stat` before committing. Twisted Metal III belongs to its respective rights holders. This is an independent project.
