# Combat behavior and verification

The comparison target is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59/src) with US Rev 1 data and cheats off. The PC runs two simulation steps per console tick. A rendered check means frames were inspected in the native OpenGL build. Exact frame comparisons with console captures are still pending.

## Standard inventory

The slot order, capacity and starting ammo follow `weapon_definitions.c`. The table lists starting ammo followed by capacity. Base damage, speed, turn, impulse and animation settings come from `weapon_tables_init.c` and `projectile_definitions.c`. Each row records what has actually been checked.

| Item | Ammo | Implementation and checks | Open differences |
| --- | --- | --- | --- |
| Machine guns | Unlimited | Alternating CAR mounts, four-tick cadence, line gradient, 10 vehicle and 20 scenery damage. Unit, sign, rendered and match checks | Bounds, line width, sound mixing |
| Fire | 2 / 10 | Tracking projectile, pickup and match coverage | Motion, recoil, trails |
| Homing | 0 / 10 | Stronger tracking and inventory logic | Steering and trails |
| Power | 0 / 5 | Unguided. Unit check for terrain occlusion and automatic cycling | Recoil and effects |
| Freeze | 0 / 10 | Freezing projectile fired by CPU cars and some specials | Command, duration and visuals |
| Napalm | 1 / 10 | Arc and contact burn | Lateral steering and surface fire |
| Remote | 0 / 5 | Second press and inventory tested | Placement, blast and impulses |
| Ricochet | 0 / 3 | Reflected velocity and upward shove | Model, bounce and hit rules |
| Speed | 0 / 30 | Short cooldown | Steering, sound and trail |
| Rain | 0 / 10 | See below. Unit, disc and rendered checks | Contact points, shadow, fixed-point rounding |
| Mortar | 0 / 10 | Arcing projectile | Tracking, model and blast behavior |
| Radar | 0 / 10 | Inventory only | Level-specific beam logic |
| Eye | 0 / 10 | Inventory only | Marker and beam logic |
| Spaceship | 0 / 10 | Inventory only | Level-specific activation |
| Lightning | 0 / 10 | Inventory only | Map activation and arcs |

Slot 14 is a dummy entry in the reference. Slot 15 dispatches to the current vehicle. The Rev 1 command table in `vehicle_drive_settings.c` contains jump, freeze, rear attack and invisibility. No separate shield or mine command appears there. Remote is a separate inventory item.

### Rain

`projectile_init.c` offsets the center mount's direction upward by 1600 in Q12. `steering_projectile.c` levels it each tick. Homing Rain is a cheat in `vehicle_weapons.c`. A second press, direct hit or expiry splits the missile. The first press arms it, and the split spends one round. A direct hit deals 200 damage.

`projectile_fan.c` sends out six moving effects. `updateMovingEffect` in `entity_render.c` and the collision callback table distinguish these from direct hits. They damage scenery on contact and leave fire for eight seconds. Contact refreshes four seconds of burning. Turbo extinguishes it. The PC uses oriented bounds for contact and averages the eight impulses through the simplified chassis.

`tests/rain.cpp` checks the first and tenth console steps, steering, held fire, manual split, all six landings, ignition, damage, extinguishing, cleanup, direct hits, timeout and rear launch. Hollywood inspection used Warthog, a second press after 20 PC steps, and chase and side views to check climb, trail, split, falling effects and fire.

## Vehicle specials

The initial disc test activates each of the 16 entries in `vehicle_special_handlers.c` and checks for sound events and finite motion. Each still needs individual behavior and visual comparison. The normal Hollywood match starts Warthog against Club Kid and Thumper.

| Car | Current behavior | Next comparison |
| --- | --- | --- |
| Auger | Drill capture | Attachment, motion and release |
| Axel | Shock ring | Expansion, contact and lift |
| Club Kid | Vortex | Pull, duration and final impulse |
| Firestarter | Flame emitter | Stream motion and burn |
| Flower Power | Tracking projectile | Spin, contact and model |
| Mr. Grimm | Unguided bolt | Heavy model and impact |
| Hammerhead | Lunge | Sustained acceleration and hit history |
| Minion | Freeze and three missiles | Spread, mounts and timing |
| Outlaw | Electric arc | Rotation and target selection |
| Roadkill | Arcing projectile | Tumbling and impact |
| Spectre | Wall-passing projectile | Tracking and rendering |
| Sweet Tooth | Detonated ring. Second press tested | Motion and ring impact |
| Thumper | Wave emitter | Traveling quad contact |
| Warthog | Three missiles. Volley and age damage tested | Spread and individual steering |
| Darkside | Freeze and flames | Combined sequence |
| Primeval | Three projectiles | Separation and target tracking |

## Running checks

Use the [build and data instructions](README.md). Run `ctest --test-dir build --output-on-failure` with `TM3_DATA` set for synthetic tests, media checks and full Hollywood rounds. Run `./build/tm3_replay --render` to check sampled frames through victory, defeat and restart. The replay covers the default roster and does not exercise every slot.
