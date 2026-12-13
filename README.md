# TM3-PC

A Linux-first native PC port of *Twisted Metal III*, based on the work in [TM3Decomp](https://github.com/TwistedDecomp/TM3Decomp). The goal is to run the original game on modern computers. This repository contains source code only.

**Hollywood deathmatch preview.** Launch as Warthog against two computer drivers. Opponents navigate the arena, collect pickups, ram and fire at you and each other. On normal difficulty one driver at a time can pursue you in Hollywood. The other can roam, chase that driver or shoot at you when you cross its path. A roaming opponent can turn to pursue you after taking enough damage from you if the pursuit slot is free. Opponents can jump and turn invisible for six seconds during combat. The radar shows their positions and the current target's health. Keep clear of exploding vehicles. Their shock waves can damage nearby cars. When your car breaks apart, the HUD shows your remaining lives and counts down to respawn. Defeat both opponents or lose your last life to end the round. Press R or Start to restart.

In Hollywood you can break the sign and use both teleporters. Restarting restores the sign and all pickups.

Use `--preview` for solo driving. The other ten world files currently run in solo mode. You can switch between 16 cars and 11 world files. OpenGL draws the original textured terrain, backgrounds, vehicles and dashboard. You can cycle between three chase distances and an in-car view, or hold look-back to check behind you.

The automatic transmission uses each car's four forward gear ratios and changes engine pitch as you drive. The dashboard shows speed, turbo, health, reserve lives, selected ammo and special energy. Turbo starts at 99 and lasts about seven seconds at full use. Drive through a spinning turbo pickup to refill it. Health and ammunition pickups use the amounts and respawn factors from the level.

Hold Ctrl for machine guns and press F for the selected slot. Hold B to aim a selected projectile behind you. The name above the radar switches to the rear target. Shots inherit your motion at launch. In a turn, the outside machine gun fires a faster shot than the inside gun. Guided shots keep their launch target when you turn or release B. Each car starts with two special attacks, two Fire missiles and one Napalm. Special ammo recharges automatically. Switching weapons carries over the remaining cooldown.

Drive Auger into an opponent head-on with the special active to catch and spin them on the drill. Hammerhead can lunge forward or backward. Close the gap during the lunge to deal special damage. Ramming adds damage on first contact based on how fast the cars move toward each other. Staying pressed against a car won’t repeat that damage.

Recoil and impacts move the car body and wheels independently. When the body pitches or rolls, your gun mounts move with it. Power pushes a car in the direction of the hit. Ricochet launches it upward and can bounce between walls and come back at you. Your own Ricochet can hit you after half a second. At high speed you can outrun a rear shot. Shots use the level’s collision map to check walls, road edges and breakable scenery.

For Remote, Rain and Sweet Tooth’s special, release and press fire again while the panel reads DETONATE. Rain climbs and levels out. Watch its shadow and split it over an opponent to spread six fires across the ground. Remote drops behind your vehicle and can also detonate on contact with another car. Move clear of the blast before triggering it.

A burning car can set nearby cars on fire. Use turbo or drive through water at speed to put out the flames. Turbo leaves a smoke trail. Fast wheel contacts kick up spray with the arena’s own textures and sounds. Staying on a burning patch costs 150 health per second. Firestarter and Darkside keep projecting flames as you steer. A rear attack with Darkside sends Freeze backward while the flames keep going forward. Thumper fires 15 waves. Each wave can push several cars and hit again while a car stays in its path.

Axel’s shock wave starts just above the body and keeps its launch angle. Fire while driving forward to send the wave ahead of you. Axel is immune to his own wave.

Club Kid’s vortex pulls nearby opponents into a spin for six seconds. Drive clear before it bursts. The final shock wave can hit Club Kid too.

Tokyo’s dish tracks the nearest opponent while you carry Radar. Fire when the dish points where you want the beam to go. Its aim stays fixed after launch. In solo preview there’s no opponent to track. In Egypt, shoot the top off the pyramid to reveal Eye. Place a marker and drive clear before pressing fire again to call down the beam.

Outlaw’s special can connect to several nearby cars through walls. Lightning and Spaceship use locations built into the level. They can hit your own car too. Shoot breakable scenery to reveal hidden pickups. Some objects take several hits even with a powerful attack.

Each wheel samples the terrain for grip and suspension travel. You can jump with at least three grounded wheels. Jumping uses 400 special energy out of 4096 and energy refills by 60 per second.

See [PORTING.md](PORTING.md) for progress and [WEAPONS.md](WEAPONS.md) for the status and tests of individual attacks. The preview starts directly in an arena. All 16 cars have working special attacks with approximate movement, timing and effects. Menus, complex scenery transitions outside Hollywood, movies, saves and multiplayer remain unported. Falling out of the world consumes a reserve life and starts a five-second respawn timer. Suspension, tire grip, collision, camera movement and shadows are approximate. Expect differences on slopes and near walls, occasional clipping and missing animated objects.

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

Track 01 contains the game data. The music player uses the separate audio BIN files for tracks 02 through 10 when available. Pass `--no-music` to disable CD music. If music is missing, check that the CUE lists each audio track in its own file and that capitalization matches on Linux.

Engine, pickup and combat sounds come from `TM3.VAB` on the data track. The game also reads the special sounds stored in each CAR file. The stereo mix follows the camera. Incoming missiles change pitch as they pass, and engines, ground fires and collisions move between channels as you turn. Pass `--no-sfx` to disable them. If you use an extracted folder without this file, the game runs without these sounds.

You can also use `--data` to supply a path for a single run. It overrides `TM3_DATA`. These alternatives work without CD music.

| Input | What to supply |
| --- | --- |
| Raw BIN | Track 01, MODE2/2352, starting at sector 0 |
| ISO | An ISO 9660 data track with 2048-byte logical sectors |
| Extracted directory | A directory containing the original files in the layout below |

```text
TM3/
  SCUS_942.49
  TM3.VAB     optional, for sound effects
  CARS/       all 16 .CAR files
  WORLDS/     all 11 .TER files and their matching .IMG files
```

Keep the uppercase disc names and remove ISO version suffixes such as `;1` when extracting. Point the program at the parent of `CARS` and `WORLDS`.

```sh
./build/tm3 --data "$HOME/Games/TM3" --world EGYPT --car SPECTRE
```

Run `./build/tm3 --help` for the full list of car and world names. The names correspond to the filenames on disc. `MENU` loads the menu backdrop as a test world.

## Controls

The first available SDL gamepad is active. You can connect or disconnect it while running. Gamepads with vibration support respond to firing, impacts, specials, jumps, turbo and vehicle destruction. Switching away from the window or restarting stops vibration. Face buttons are identified by position, with Xbox labels in parentheses.

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Steer | A / D or left / right | Left stick or D-pad |
| Accelerate | W or up | Right trigger or south (A) |
| Reverse | S or down | Left trigger or east (B) |
| Brake | Space | West (X) |
| Turbo | Hold Shift | Hold left stick click |
| Jump | J | D-pad down |
| Cycle camera | V | D-pad up |
| Look back | Hold B | Hold right stick click |
| Restart match or move to next solo spawn | R | Start |
| Previous / next world | Q / E | |
| Machine guns | Hold Ctrl | Left bumper |
| Fire selected item | F | Right bumper |
| Cycle inventory | Tab | North (Y) |
| Next car | C | |
| Toggle fullscreen | F11 | |
| Quit | Esc | Hold Back / View and press Start |

### Special energy commands

Hold **Left Alt** and tap the arrow keys, or hold **Back / View** and tap the D-pad. Finish within 23 original game ticks (about 0.77 seconds). You can keep driving with WASD or the left stick and triggers.

| Action | Sequence | Energy | Effect |
| --- | --- | --- | --- |
| Jump | ↑ ↑ ← | 400 | Launches the car if at least three wheels are grounded |
| Freeze | ← → ↑ | 1600 | Fires a Freeze shot without using inventory ammo |
| Rear attack | ← → ↓ | 200 | Fires the selected item backward and uses its ammo |
| Invisibility | ↑ ↓ ← → | 1638 | Makes your car translucent and hides it from CPU firing decisions for six seconds |

The sequence spends energy even if a jump fails or a rear attack has no ammo. J and D-pad down still give direct access to jump. Hold B or right stick click to use the existing rear view and fire normally with the selected item's cooldown.

## Development and checks

```sh
ctest --test-dir build --output-on-failure
./build/tm3 --smoke-test
```

The unit tests use synthetic game data and an SDL virtual controller. CTest skips the media and Hollywood match tests unless you set `TM3_DATA`. The media check (`--check`) loads every world and car, drives from all eight Hollywood spawns, checks camera views, shifting, pickups, scenery changes that release hidden items, all 16 specials, sign destruction, teleporters and available engine sounds without opening a window. The Hollywood test (`./build/tm3_replay`) runs three matches with each input method, keyboard and SDL virtual gamepad. One driver attacks, one coasts after two seconds and one stays idle. It checks pickups, the Freeze command, damage, both vibration motors, respawns, victory, defeat and restarting. Run `./build/tm3_replay --render` to check OpenGL frames during the matches and after each restart. The arsenal test checks Rain’s climb, manual split, six fires, sustained damage and turbo escape for each car. It also checks that water extinguishes Warthog in Hollywood. Separate runs test Firestarter, Darkside and Thumper against a moving opponent. Three more matches put the CPU in control of those cars and check that each driver chooses its special, gets the attack into play and defeats an idle player. The test then runs 27 additional Hollywood matches across the machine guns, ten standard items and all 16 specials. It supplies one round for missing items in the test only. Use `./build/tm3_arsenal --render` to check frames from each match. It also checks when a wall hides explosions and sonic waves and how close to the camera each effect can appear. With `TM3.VAB` present this also mixes the full match in memory and checks for finite output and distinct stereo channels.

The smoke test needs game data and an OpenGL context. It renders all four views and look-back in a hidden window, checking each frame for errors and a nonuniform image. For a headless run, try

```sh
SDL_VIDEODRIVER=offscreen SDL_AUDIODRIVER=dummy ./build/tm3 --smoke-test
SDL_VIDEODRIVER=offscreen ./build/tm3_replay --render
```

The application entry point, command-line options and preview loop live in `src/app/`. The native code follows [TM3Decomp revision cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59). Useful starting points for continuing the port are listed below.

| PC source | Corresponding TM3Decomp sources |
| --- | --- |
| `src/assets/disc.cpp` | `docs/rev1_build_inputs.sha256`, `src/disc_file_read.c` |
| `src/assets/car.cpp`, `src/assets/terrain.cpp` | `src/map_rebase.c`, `include/tile_map.h`, `src/prepare_world_image_pack.c`, `src/vehicle_model.c` |
| `src/render/renderer.cpp` | `src/draw_visible_terrain_tiles.c`, `src/vehicle_draw.c`, `src/map_shade.c` |
| `src/game/drive.cpp`, `src/input/input.cpp` | `src/vehicle_spawn.c`, `src/intersect_segment_with_face.c`, `src/vehicle_drive_update.c`, `src/vehicle_input_update.c` |
| `src/game/physics/response.cpp` | `src/contact_impulse.c`, `src/vehicle_contact_setup.c`, `src/vehicle_contact_springs.c`, `src/motion_step.c`, `src/vehicle_wheel_update.c` |
| `src/game/suspension.cpp`, `src/game/collision.cpp` | `src/vehicle_contact_springs.c`, `src/vehicle_physics_init.c`, `src/contact_point_collision.c`, `src/vehicle_wheel_update.c` |
| `src/game/transmission.cpp` | `src/vehicle_contact_recovery.c`, `src/vehicle_contact_setup.c`, `src/wheel_friction_update.c` |
| `src/game/camera.cpp` | `src/player_camera_update.c`, `src/update_vehicle_camera_basis.c` |
| `src/assets/placements.cpp`, `src/game/pickups.cpp` | `src/pickup_init.c`, `src/pickup_draw.c`, `src/handle_vehicle_pickup_contact.c`, `src/update_pickup_respawn.c` |
| `src/game/inventory.cpp`, `src/game/vitals.cpp` | `src/weapon_definitions.c`, `src/collect_weapon_ammo.c`, `src/vehicle_damage.c`, `src/vehicle_respawn.c` |
| `src/game/ai/targets.cpp` | `src/consider_damage_source_as_target.c`, `src/actor_owner.c`, `src/actor_behavior_path.c`, `src/actor_steering_state.c`, `src/navigation_roaming_search.c`, `src/prepare_weapon_aim_target.c` |
| `src/game/ai/actions.cpp` | `src/actor_control_init.c`, `src/actor_target_list.c`, `src/navigation_asin_table.c`, `src/actor_action_select.c` |
| `src/assets/navigation.cpp`, `src/game/ai/pursuit.cpp` | `src/navigation_bindings.c`, `src/navigation_target_search.c`, `src/actor_navigation_trigger.c` |
| `src/assets/placements.cpp`, `src/assets/terrain.cpp` | `src/tile_map.c`, `src/map_entry_fragments.c`, `src/apply_vehicle_transform_trigger.c`, `src/textured_quad_effect_draw.c` |
| `src/game/battle/` | `src/vehicle_pair_collision.c`, `src/vehicle_spawn.c`, `src/elimination_round.c` |
| `src/game/battle/aim.cpp`, `src/game/battle/fixed.cpp` | `src/vehicle_aim_target.c`, `src/prepare_weapon_aim_target.c`, `src/norm_register_core.c` |
| `src/game/battle/projectile_contact.cpp`, `src/game/battle/vehicle_frame.hpp` | `src/vehicle_contact_test.c`, `src/vehicle_bounds_faces.c`, `src/intersect_segment_with_face.c`, `src/bullet_flight.c` |
| `src/game/battle/projectiles.cpp`, `src/game/battle/flight.cpp` | `src/projectile_init.c`, `src/bullet_flight.c`, `src/homing_projectile.c`, `src/steering_projectile.c` |
| `src/game/battle/combat.cpp`, `src/render/effects.cpp` | `src/vehicle_frame.c`, `src/weapon_tables_init.c`, `src/terrain_loader.c` |
| `src/game/battle/particles.cpp`, `src/render/effects.cpp` | `src/burst_particle.c`, `src/update_burst_particle.c`, `src/draw_burst_particle.c`, `src/billboard_quad_draw.c` |
| `src/assets/effects.cpp`, `src/render/specials.cpp` | `include/textured_quad.h`, `src/textured_quad.c`, `src/strip_subdivision.c` |
| `src/render/projectiles.cpp`, `src/render/effects.cpp` | `src/projected_line.c`, `src/vehicle_frame.c`, `src/vehicle_draw.c`, `src/billboard_quad_direct_draw.c` |
| `src/game/battle/ground.cpp` | `src/toggle_remote_bomb.c`, `src/entity_render.c`, `src/ground_effect_rays.c`, `src/trace_map_ground_height.c` |
| `src/game/battle/rings.cpp`, `src/game/drive.cpp` | `src/ring_projectile_update.c`, `src/moving_area_effect_update.c`, `src/ring_contact_damage.c`, `src/collision_grid.c`, `src/vehicle_contact_setup.c` |
| `src/game/physics/map_trace.cpp` | `src/map_segment_collision.c`, `src/intersect_segment_with_face.c`, `src/map_segment_projection.c`, `src/trace_map_ground_height.c` |
| `src/game/battle/ricochet.cpp` | `src/ricochet_projectile.c`, `src/map_segment_collision.c`, `src/record_projectile_vehicle_contact.c` |
| `src/game/battle/beams.cpp` | `src/grid_entity_update.c`, `src/map_target_strip.c`, `src/map_strip_update.c`, `src/strip_subdivision.c` |
| `src/game/battle/debris.cpp` | `src/vehicle_explode.c`, `src/model_debris.c`, `include/debris_motion.h` |
| `src/render/hud.cpp`, `src/game/battle/messages.hpp` | `src/hud_frame_init.c`, `src/vehicle_hud.c`, `src/hud_message_panel.c`, `src/timer_reset.c` |
| `src/assets/vab.cpp`, `src/audio/effects.cpp` | `src/vab_sample_upload.c`, `src/vehicle_frame.c` |
| `src/audio/spatial.cpp`, `src/audio/voices.cpp` | `src/calculate_spatial_volume.c`, `src/doppler_pitch.c`, `src/sound_voices_update.c` |
| `src/audio/music.cpp` | `src/main.c`, `src/cd_audio.c` |

The console sources rely on 32-bit pointers, PsyQ and MIPS instructions. The PC implementation decodes file offsets explicitly, builds GPU meshes, and uses a fixed simulation step. OpenGL is the first graphics backend.
