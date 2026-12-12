# Hollywood deathmatch

The Linux build launches into Hollywood with two computer drivers. A round ends in victory or defeat. Press R or Start to play again. The reference is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59) and the US Rev 1 disc. See [README.md](README.md) for setup, controls and source mappings.

## Progress

| System | Available | Remaining work |
| --- | --- | --- |
| Driving | CAR ratios and contact dimensions, four terrain probes, material friction, wheel travel, ramp launches, jumps, wall sliding | Match contact forces and handling against retail |
| Vehicle life | CAR health, damage, repairs, damaged meshes, reserve lives, ram and projectile damage, per-part debris and five-second respawn | Exact impact points and impulses |
| Combat and pickups | Health, ammo and turbo pickups, inventory, firing, 16 vehicle specials, detonation and impact effects | Precise item timing and contact response |
| Opponents | Two CPU drivers, directed navigation, pursuit, obstacle recovery, CAR action weights | Tactical driving and pickup routing |
| Level | Textured Hollywood terrain, sign destruction, both teleporters, 27 billboard effects | Original fragment motion, phase and blend details |
| Presentation | Four views, rear view, radar, target health, status and inventory panels, CD music, engine, pickup and battle samples | Trail detail and audio balance |
| Match | Hollywood win, loss, reserve lives and restart | Retail timing and presentation |
| Verification | Synthetic physics, SDL virtual gamepad, keyboard and virtual-pad matches, media checks and offscreen OpenGL | Physical pad and listening tests |

## Reproducing a round

After setting `TM3_DATA`, run `./build/tm3` for the default Warthog match. The full replay test uses keyboard state and an SDL virtual controller, including a queued R key or Start button event after each outcome. The pilot collects a pickup, uses the Freeze command, checks that an opponent freezes and must win within five simulated minutes. The second round drives for two seconds, brakes without firing and requires the opponents to exhaust both reserves and destroy the last car. The test then drives again after the second restart. A vehicle leaving the arena fails the check.

Use `./build/tm3_replay --render` to sample OpenGL frames during play, pickups, respawns, both outcomes and restarts. This requires a graphics context. The default CTest replay runs without a window.

The Linux release build passed all four CTest checks with US Rev 1 data. The pilot brakes in tight turns and releases the selected attack button between shots. Timings vary as simulation accuracy improves. Offscreen OpenGL checks covered all 16 cars in Hollywood and all 11 world files in solo mode. Audio checks used SDL’s dummy device.

## Physics notes

The simulation runs at 60 Hz. The jump uses one 30 Hz impulse along the car's up axis. J and D-pad down provide direct access alongside the jump sequence. Terrain collision uses the material index stored in each face and the corresponding surface kind. A reduced chassis model combines four wheel springs and sweeps the body corners. The original simulates eight contact points and 28 spring pairs. Rollover, precise slip and suspension coupling still differ.

The media check drives Warthog for ten seconds from every Hollywood spawn with steering and a jump request. Synthetic tests cover spring settling, takeoff, landing, partial contact, ice, fatal surfaces, ramp exits, a glancing wall impact and a ram against a steep bank. A center sweep checks the road between the axles. The suspension checks roof clearance after lifting the body on a bank under a low ceiling. Vehicle separation checks terrain and both chassis heights. At a corner the car stops short along the original path to avoid crossing the adjoining face. A separate center sweep catches impacts when both bumpers straddle the corner.

## Vehicle state and inventory

Normal difficulty uses CAR health rows 1 and 2 for the player and computer drivers. The renderer switches to the second geometry range below half health. Falls and vehicle impacts apply damage. Tests inject nonlethal hits, healing and repeated deaths. Reserves start at two. Manual spawn changes reset solo preview state.

Destruction launches the damaged CAR parts from their authored origins with the vehicle’s velocity. A fatal projectile records the point of contact. Ricochet and deaths without a projectile use the car origin. The blast size uses the diagonal of the original model bounds. A textured shock wave expands for 30 console ticks and can damage other cars. Debris uses a separate random stream. Parts burst on terrain contact. The three-row message panel reports reserve lives, depleted turbo and unavailable actions. A separate countdown below the explosion shows the respawn delay.

Hollywood has 33 unlinked pickup records. The right panel shows the selected slot, quantity and rotating terrain model. The model projection is approximate. The inventory supports collection, selection and firing. Health timers use the normal difficulty multiplier. Linked items become available when their owning object reaches its empty state. Multi-stage and deferred transitions outside Hollywood are pending.

## Hollywood opponents

The TER stores 72 navigation nodes and 260 directed edges in two height regions. Drivers use the authored route costs and arrival distances, visibility tests, prediction and steering. The pursuit controller currently uses terrain traces in place of the original navigation slot tests. It can still get stuck in tight turns. The normal difficulty limit at offset 286 of the map settings allows one pursuer in Hollywood. The other driver can follow a roaming route of up to 15 nodes and acquire an eligible visible car. A timed detour of two to five nodes releases the pursuit slot. Roaming uses randomized link costs and the PC priority queue. Attack selection considers visible vehicles in the same region, skips CPU cars below 30 percent health, and uses the CAR and TER weights for four angular sectors and three ranges. Detonation uses the CAR proximity settings. The port uses independent random streams. Tactical pickup routing, damage-based retargeting and precise path recovery are pending. Contact resolution uses oriented footprints, relative speed and CAR damage multipliers. The player has two reserves, and the two opponents have one car each. The starting lineup is fixed for testing with Outlaw as a substitute when needed.

Combat runs on the staggered four-phase schedule from `update_actor_controls.c`. Each driver evaluates the current targets every eight PC steps. The normal difficulty settings in `actor_control_init.c` set a jump countdown from 0 to 224 and an invisibility countdown from 225 to 899. Only narrow front and rear sectors advance those timers. A jump takes priority. The driver holds machine-gun input between decisions and can retain a pending secondary shot during a cooldown. The map supplies a separate interval for roaming and CPU pursuit. A guided shot uses the pursuit target at launch even when another car triggered the attack. Steering and route following still run at 60 Hz.

The media check follows the first 90 seconds of Hollywood and allows up to 180 seconds for a handoff across respawns. Both drivers must approach Warthog and take turns pursuing it. It checks the pursuer limit on every frame, observes one driver pursuing the other and requires player damage. Unit tests exercise weighted paths, sustained contacts, victory, defeat and roster reset. The Hollywood replay uses the same controls as the application and exercises both outcomes and restart.

## Combat

`src/game/battle/commands.cpp` recognizes the four Rev 1 direction sequences from `vehicle_drive_settings.c` within 23 console ticks. The PC controls reserve a modifier for sequences to avoid triggering movement, jump or camera actions. Energy recharges one unit per PC step. A rear command calls the same item handler as a normal press and bypasses the pending cooldown. Freeze launches separately. Invisibility excludes the car from CPU firing lists. It does not cancel projectiles in flight. Directional input is sampled at simulation steps. Very short taps between steps can be missed.

Player targeting scores each live opponent by alignment and range. The HUD, rear fire and Freeze command use the same selector. The selector rounds the PC pose to console coordinates and normalizes the displacement with the GTE reciprocal square root calculation. The car pose itself still comes from the PC suspension and steering simulation.

See [WEAPONS.md](WEAPONS.md) for the comparison of individual attacks. Machine guns alternate between the left and right CAR mounts. Rain launches from the center mount and leaves six ground fires after splitting. Player cycling copies the selected slot’s remaining delay. CPU drivers select slots directly and retain independent timers. The rear command bypasses the timer. Special ammo regeneration runs after commands at 30 Hz. Direct shots trace an entire 30 Hz segment against terrain. A midpoint sphere filters vehicles before the segment is tested against the six CAR faces. The next console tick resolves the recorded hit. See `src/game/battle/projectile_contact.cpp`. Ricochet traces a complete tick at a time, reflects the endpoint across up to three faces and checks sphere overlap at the midpoint. The TER loader retains the material index separately from the surface kind for these reflections. Computer drivers select attacks from the per-car and world probability tables. Projectile speeds, steering, mounts and audio settings are in `src/game/battle/projectiles.cpp`. Launch direction, homing corrections and Rain leveling use Q12 vectors in console coordinates. Each tick applies the signed product shift for travel, splits that displacement into two PC steps and updates steering. The launch pose and body velocity still come from the PC chassis. Napalm and Mortar change heading one tick before the velocity follows. Blast rings track contacts individually. Pickups, rings and persistent effects share the strict integer sphere test. Vehicle radius comes from the unscaled CAR bounds. The root and normalization routines in `src/game/battle/fixed.cpp` calculate the console mantissas without storing lookup tables. Recoil and hit impulses use the mean of wheel and chassis responses. Rendering uses TER models, sampled trails, projected shadows and burst sequences. The road and wall sweeps include hard landings and glancing contacts after knockback. The mixer plays VAB effects with approximate distance attenuation.

Warthog fires a triple volley with age-dependent damage. Minion adds a Freeze shot 200 units above the center launcher in vehicle space. Primeval uses the unmodified mounts. All 16 specials activate. The port handles sustained attacks, shock waves, the vortex, fire, freezing and special regeneration. A second press detonates Remote, splits Rain into six projectiles or triggers Sweet Tooth’s blast. Manual and CPU triggers use the last completed 30 Hz step. Sweet Tooth’s impact particle uses the endpoint and the shock wave uses the midpoint. Private VAB banks in the CAR files supply special sounds. The media check activates each car’s special. Firestarter and Darkside emit growing pairs of camera-facing sprites. Thumper emits textured quads aligned to the original launch direction. `src/game/battle/streams.cpp` handles their motion and repeated midpoint contacts every console tick. These effects stop at terrain and may hit more than one car. A renewed burn schedules a short CPU turbo response. The PC projects chassis velocity in place of the original average of contacts six and seven.

`src/game/battle/arcs.cpp` shares the rotating node and textured ribbon routines between Outlaw, Lightning and Spaceship. The TER spawn point table supplies the locations for the two level items. Each ribbon tracks one target. Its endpoint tests contacts independently of the path drawn on screen. The map effect uses a reduced white tint in OpenGL.

Club Kid’s vortex follows `ground_area_effect_init.c` and `ground_area_effect_update.c`. The port traces to the road beneath the vehicle and scales and rotates the third TER effect model. After 180 console ticks, the vortex gives way to a separate shock wave, two bursts and 12 spinning triangles. Sweet Tooth shares the burst and triangle effects. The vortex, Auger drill and Outlaw node keep their sample cursors while pitch or distance changes. The mixer honors loop markers on these voices and releases them when the effect ends or the match resets.

`src/game/battle/beams.cpp` implements the shared beam for Radar and Eye. Tokyo’s dish reads the mode 1 grid record and colored textured faces from the TER file. Egypt’s Eye and Remote share ground placement in `src/game/battle/ground.cpp`. Each uses the midpoint of transformed CAR contacts 4 and 5. Remote traces eight spokes at five elevations for scenery damage. Map intersections still use floating point. The renderer subdivides a 512-unit-wide strip and tiles the level texture along its length. Collision uses the midpoint and half-length of the latest step. The PC uses the same reduced-opacity overlay as Lightning with the RGB fade from the map settings.

The contact specials in `src/game/battle/contact.cpp` use vehicle overlap and travel. Hammerhead damages each closing target once per lunge. Auger checks the front face, tracks the captured driver and rotates the target visually. The simplified suspension still resolves upright. Axel's ring keeps its original forward velocity and fades over 15 console ticks. The renderer alternates Sweet Tooth and Outlaw parts every three console ticks and uses the corresponding steering transforms on Axel, Firestarter and Mr. Grimm.

The `arsenal` test exercises all ten standard items, machine guns and all 16 specials in full Hollywood rounds. The separate input replay covers the default Warthog lineup.

Steering, recoil, mount offsets, area damage, emitter motion, lingering effects and regeneration timing still need comparison with retail. Rings, beams, flames, turbo and freeze visuals combine original textures with approximate geometry.

## Hidden pickups

US Rev 1 has 32 pickups linked to 27 destructible objects across seven worlds. The loader retains the TER packet ranges and collision faces for every frame. A collision face may change with a frame while ignoring damage. Each hit advances at most one state, with damage carried forward. The final state releases the linked items. Restarting restores each object and hides the items again.

`--check` fires short machine-gun segments into damageable faces, checks collection at the released positions and restarts. This verifies each link independently of driving routes. Visual inspection covered Egypt’s pyramid, the Hangar 18 enclosure, North Pole and a four-state monument in London. The port switches geometry immediately. Deferred transition animation, fragment motion and corresponding changes to navigation links still need work.

## Hollywood scenery

The map has one destructible entry. The sign uses a 50-point threshold, twelve packet references and one collision face. The port hides the associated near-detail geometry, disables its collision, scatters fragments and restores everything on restart. Fragments currently separate by triangle. The two transform triggers read position, heading, radius and destination from the TER. Billboards use camera-facing quads and approximate additive blending.

The media check shoots the sign, verifies collision before and after destruction and after restarting, then tests both teleport destinations, orientation and velocity reset.
