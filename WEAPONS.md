# Combat behavior and verification

The comparison target is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59/src) with US Rev 1 data and cheats off. The PC runs two simulation steps per console tick. A rendered check means frames were inspected in the native OpenGL build. Exact frame comparisons with console captures are still pending.

## Standard inventory

The slot order, capacity and starting ammo follow `weapon_definitions.c`. The table lists starting ammo followed by capacity. Base damage, speed, turn, impulse and animation settings come from `weapon_tables_init.c` and `projectile_definitions.c`. Each row records what has actually been checked.

| Item | Ammo | Implementation and checks | Open differences |
| --- | --- | --- | --- |
| Machine guns | Unlimited | Alternating CAR mounts, four-tick cadence, flash position, tracer width, 10 vehicle and 20 scenery damage. Unit, sign, rendered and match checks | Pixel coverage and sound mixing |
| Fire | 2 / 10 | 300 direct damage, Q12 steering, yellow trail and recoil | Compare launches during suspension travel |
| Homing | 0 / 10 | 400 direct damage, Q12 steering, target loss and purple trail | Close turns |
| Power | 0 / 5 | 800 direct damage, terrain occlusion, recoil, eight-contact knockback and automatic cycling | Wall and slope response |
| Freeze | 0 / 10 | 200 direct damage, three seconds frozen, brake and crossed sprites | Ice blending and sound |
| Napalm | 1 / 10 | 600 direct damage and contact burn. Ground hits leave three fires and a fast ring | Placement on uneven terrain |
| Remote | 0 / 5 | Rear contacts, manual and proximity triggers, owner damage, tile boundaries and 40 scenery rays tested | Distant contacts and slopes on console |
| Ricochet | 0 / 3 | 400 damage, lift, midpoint contact, multiple faces and owner grace period | Compare oblique bounces and spin against captures |
| Speed | 0 / 30 | 80 direct damage, short cooldown, Q12 steering and short trail | Compare launches during suspension travel |
| Rain | 0 / 10 | Climb, fan, slope impacts, burst animation, sustained burning and tapered shadow checked below | Compare flame blending and timing in console footage |
| Mortar | 0 / 10 | 500 direct damage, delayed lateral tracking, high arc and slow ring | Compare lift with console footage |
| Radar | 0 / 10 | Q12 dish tracking, launch, rotated beam texture, contact and tile exit tested | Compare tint with retail |
| Eye | 0 / 10 | Egypt marker, signed beam steps, rotated texture, ignition, shock wave and tile exit tested | Ground placement on slopes |
| Spaceship | 0 / 10 | Six Hangar 18 nodes, damage, lift and height gate tested | Lighting and contact impulse |
| Lightning | 0 / 10 | Map nodes, height gate and activation tested | Screen tint and contact impulse |

`tests/standard.cpp` checks the nine other standard items individually on synthetic terrain. It covers direct hits, cooldowns, steering, status changes, wall reflection, blast growth and contact triggers. Launch frames for all ten inventory items were inspected in Hollywood using a local test harness with the selected slot stocked. Napalm and Mortar impacts were also inspected. Each slot and the machine guns have a dedicated full Hollywood round in `tm3_arsenal`.

Slot 14 is a dummy entry in the reference. Slot 15 dispatches to the current vehicle. The Rev 1 command table in `vehicle_drive_settings.c` contains jump, freeze, rear attack and invisibility. No separate shield or mine command appears there. Remote is a separate inventory item.

### Projectile flight

`tests/standard.cpp` checks the first steering correction on a stationary target 1600 units to the right and 3000 ahead. Fire, Homing and Speed acquire lateral velocities of 448, 936 and 148. Power stays straight. Homing stops correcting when the target dies. Napalm, Mortar and Roadkill project target displacement onto the horizontal components of the previous right column. The turn is limited in either direction. The forward column changes one tick before the velocity.

A local MIPS comparison ran the US Rev 1 weapon table initializer, projectile initialization and flight routines from the disc executable. The comparison used a stationary launcher, the same starting position and aim columns, seed 1 and a moving target that disappears on tick 33. Each of 18 variants ran level, banked forward and banked rearward. Position, velocity and all nine rotation components agreed at launch and on each of the next 39 ticks, for 2,160 matching states. `tests/flight.cpp` retains one synthetic checkpoint per variant and checks the target pivot on a bank.

Repeating the comparison with unequal front contact velocities gave another 2,160 matching states. A high-speed rear run checked 20 states per variant and found a difference in Ricochet spin. After correcting the unsigned speed limit all 360 states matched.

A separate comparison triggered Rain and Sweet Tooth’s head after 1, 10, 31 and 58 ticks in each of the three launch orientations. All 24 cases matched the disc routines for position, velocity and rotation at detonation. Rain also matched all six drop velocities in each case, and Sweet Tooth matched the center of the expanding ring.

The harness emulated the required GTE operations, supplied target positions and disabled terrain, vehicle impacts, recoil and sound. It compared guidance in open space. The normal PC game uses separate random streams, so the timing of spread draws in a full match can differ. Sweet Tooth’s head, machine guns and map pickups use separate checks. The harness and executable stay outside the source distribution.

### Terrain contacts

`map_segment_collision.c` scans columns toward the destination and follows each tile’s face list in order. `tests/map_trace.cpp` checks the signed edge test, a miss one unit outside a triangle, wide plane products, ties after Q12 division, traversal in both directions, inactive faces and missing tiles. The disc check reads Hollywood’s 3,044 collision indices and tests the sign before destruction, after destruction and on restart.

A bullet stops at its previous endpoint when the next tile is missing. Spectre ignores terrain. Rain’s six drops each ignite at the end of a full step. Flame and wave segments stop before they can damage a vehicle across that boundary. Remote, Eye and projectile shadows truncate the interpolated ground height. A flat road at height zero can return four units when traced from height 120. Tests cover each of these cases.

### Ricochet

`ricochet_projectile.c` traces the full tick from the previous endpoint. Mode 2 of `projectSegmentOntoFace` reflects unused travel and adds 1.5 units of clearance. A second face can therefore change the final endpoint. Material index 7 and the fourth collision end the shot. The outgoing direction depends on the corrected endpoint and the last normal.

A rear shot can inherit more forward speed than its launch speed. The GTE multiplies by a signed 16-bit value, but the rebound and spin code reads the speed limit as unsigned. At exactly 5000 units per second the first step has zero horizontal travel and the ball rolls backward. `tests/flight.cpp` checks both sides of that threshold and a wall reflection after the car exceeds it.

The rendered center and the 80-unit contact sphere sit 64 units above the segment midpoint. Contact uses the car's bounding sphere, accepts the owner from tick 16 and saves the car’s origin. The next tick resolves damage and the burst at that point, even if the car has moved. Leaving the map at the midpoint ends the shot before it can hit a car. `tests/standard.cpp` checks the sphere boundary, early and late wall contacts, a two-wall rebound, material 7, a trapped shot and the return hit. OpenGL inspection in Hollywood covered the approach, impact and rising rebound at the roadside barrier.

### Player targeting

`vehicle_aim_target.c` measures range between vehicle centers. Alignment uses the direction from the shooter's transform origin to the other car's center. The pivot adds the signed, shifted half-height vector to the integer body origin. Height affects normalization. Only the horizontal axes enter the dot product. Rear fire reverses the aim axis. `tests/aim.cpp` covers pitch, body height, tied scores, rear fallback, invisibility, destroyed cars and the Freeze command. A rendered Hollywood check with Club Kid ahead and Thumper behind confirmed that the HUD and Homing shot selected the same car in each direction.

### Machine guns

`vehicle_frame.c` records the firing mount once and uses it for the flash, bullet and sound. The flash lasts one console tick. `vehicle_draw.c` hides it in the driver’s cockpit and on invisible opponents unless frozen. The flash texture uses a quarter of the authored width and height, with each half extent truncated to an integer.

`projected_line.c` uses the bullet’s actual start and end. The PC retains the completed segment across the intermediate frame, including a shortened endpoint at a wall. The line runs from red to yellow. `tests/projectile_render.cpp` checks the clipped segment, the two projected widths, head-on and behind-camera cases, release while moving, camera visibility and the next mount. Front and side Hollywood views showed Warthog’s alternating flashes and a ten-point hit on Club Kid. A separate Hollywood run checked three consecutive flashes per car while accelerating and steering. All 48 positions agreed with the selected CAR mount, and both firing sides were inspected on all 16 cars. Exact line rasterization and overlap with other vehicles remain open.

### Moving launches

`vehicle_frame.c` uses contact 7 for the left gun and 6 for the right. Missiles, Axel’s ring, Thumper’s waves and the flame emitters use the average before projecting onto the launch axis. `tests/launcher.cpp` checks adjusted CAR corners, alternating shots, forward and rear fire, fractional velocity, turning and respawn. `tests/streams.cpp` checks integer flight displacements and midpoint truncation. Flame jitter is applied to the local mount before rotating it.

The port adds each upper front contact’s spring velocity to the speed from driving and turning. After a side impact the two guns can inherit different speeds even with the steering centered. A Hollywood right turn with Warthog gave forward contributions of 1400 on the left and 1207 on the right, with an average projection of 1304 at the sampled frame. The visual check also covered Firestarter and Thumper firing into a turn.

### Computer opponents

`tests/actions.cpp` checks the four-phase decision schedule, machine-gun hold, secondary cooldown, target loss, jump priority and invisibility. A controlled match keeps one opponent facing the player to check that jumps occur and visibility returns after six seconds. `tests/streams.cpp` checks the delayed turbo response to repeated flame hits.

A native Linux check ran TM3Decomp’s `buildActorTargetList` with an unobstructed navigation trace and the port’s `SquareRoot0` helper. The CPU attack sector and distance band agreed on 500,000 cases, including strict angle and range boundaries. This isolates the target math. Visibility, physics, random rolls and complete match outcomes still need separate checks. Unit cases cover tilt, coincident positions, quantized range, the strict search radius and the player’s eight-step sample interval.

A second native check compiled `actor_action_select.c`, `actor_target_list.c` and `game_random.c` together. Each of the 16 cars used its Hollywood settings for 25,000 two-target trials. Each trial started with the same random seed on both sides, no active detonators, a ready action timer and no energy command due. The PC matched the selected slot, firing direction, machine-gun request and final random state on all 400,000 decisions. These included 131,200 secondary requests and 51,525 rear attacks. Both checks used local source and a clear line of sight.

Remote uses the deployment location and region. After 75 decisions, the computer can trigger it without a nearby victim once clear of the blast. Rain and Sweet Tooth’s head check their current positions. Action probabilities use the normal difficulty CAR and TER tables. The PC uses independent random streams.

The eligible sector determines the attack and its direction. Forward and rear shots keep the current pursuit target. Without a pursuit target the CPU can lock onto the player through the normal selector. `tests/actions.cpp` checks the pursuit limit, death, timed detours, visibility, handoff and fallback selection. A rendered Hollywood run showed Club Kid chasing Warthog and Thumper chasing Club Kid. Thumper took over pursuit of Warthog during Club Kid’s detour. The port now checks the level’s one-sided navigation segments before selecting a target and when starting a route. `tests/navigation.cpp` covers segment winding, endpoints, disabled segments and the 8192-unit route probe limit. The map’s dynamic changes to navigation segments are still pending.

A roaming opponent or one pursuing another CPU can switch to the player when cumulative player damage exceeds 1,800, or 1,000 for Primeval. The original checks a strict threshold, a free pursuit slot and a path to the player’s node. An occupied slot keeps the accumulated damage for the next hit. A failed path search or a new pursuit assignment resets it. Burn ticks and animated flame contact carry no source. Thumper’s traveling waves do.

`tests/actions.cpp` checks the threshold, source attribution, timed detours, a full roster and failed path searches. `--check` reads all 16 thresholds from the disc and uses a Power missile against Thumper in Hollywood. With prior damage set to 1,000 and 1,001, the test distinguishes 1,800 from 1,801 before Thumper’s first normal decision. A separate rendered check used three simultaneous Power impacts to observe Thumper returning fire. The PC processes each driver’s hits at the end of the step in roster order. Simultaneous claims on the pursuit slot may resolve in a different order on console.

### Hits and destruction

The CAR loader measures all undamaged high-detail vertices with their part offsets. Projectile tests use the original minimum and maximum on each axis. Homing, electricity and ring damage use the vehicle pivot half a model height above its origin. The PC converts the chassis axes to Q12 for mount transforms and contact projections. Direct shots clip a complete tick of travel to terrain. A sphere at the segment midpoint uses half of the truncated length. Surviving vehicles are checked against unscaled model faces in both directions. On the first missed face, a strictly interior endpoint counts. Terrain wins a distance tie. Damage and impact effects resolve one console tick later.

`tests/projectile_contact.cpp` checks edge crossings, an inside endpoint, reversed and rotated projections, a sloped mount, two vehicles and a moving target beside a wall. As in `vehicle_contact_test.c`, a second local candidate is compared to the previous world hit before rotation. PC roster order can differ from the original collision grid. Hollywood frame checks covered machine guns, Power, Freeze and Warthog’s volley. The three volley hits dealt 143, 145 and 147 damage in that run.

Rings, ground effects and pickups use strict sphere overlap with integer pivots. `tests/rings.cpp` checks tangent contact, growth, damage, radial push and vertical lift. Each component uses its own signed falloff in `ring_contact_damage.c`. At 2,048 units the response reaches zero. Beyond that distance a large ring can pull a driver inward and restore health up to the maximum. A separate test checks that a strong upward impulse retains its low bit through contact mass scaling.

The collision grid limits which spheres can meet. A stationary blast registers its center and four corners one tile away on each diagonal. A corner must overlap the car before it can request a test against the real sphere. For example, a horizontal separation of 2,049 units can span two or three tiles depending on the starting position. Only the first case can reach the car. A vortex keeps its corners at the original launch height after its center moves to the ground. Axel replaces his corners during each update, so only the moving center registers. Wreck and terrain beam blasts have no attacker. A direct beam hit still credits the firing car.

A local Linux comparison compiled the TM3Decomp ring, entity list, collision grid and contact routines as C. It checked 2,000 synthetic cases each for Remote, Sweet Tooth, Napalm, Mortar, Roadkill, Axel, wrecks, beam impacts and the vortex burst. All 350,000 updates matched for age, position, radius, hit history, damage and impulse. The comparison used the port’s vector length and normalization helpers on both sides and supplied test doubles for allocation, sound and vehicle response. It covers the ring logic in isolation. Full console timing and appearance remain open.

Remote and Eye use scaled rear corners, including the offsets on asymmetric models. The ground trace ends at console Y = 16,384. The Remote test hits breakable scenery at the end of a ray and checks 500 damage. As in `ground_effect_rays.c`, debris and sound use the first endpoint on the spoke indexed by elevation. The Hollywood test driver waits until clear of the damaging radius before pressing fire again.

Hollywood frame checks covered Axel’s moving wave, Roadkill’s projectile, Sweet Tooth’s second press, Remote knockback and a wreck blast. Mesh tests check the signed sine rounding, closure of all 32 segments and the peak on a banked Axel launch.

`tests/combat.cpp` covers an asymmetric model, a miss on the narrow side, a fatal gun hit, blast position and size, delayed ring contact, damage falloff, lift and expiry. In a local Hollywood test a gun hit destroyed Club Kid. Warthog took damage once as the ring expanded and the ring disappeared while debris was still moving. The main replay also enters the Freeze command through the keyboard and virtual gamepad during a winning round.

### Ammo and cooldowns

`tests/inventory.cpp` checks starting ammo, all 13 weapon pickup IDs, capacity limits and automatic selection after running empty. The selected slot counts down except while its detonator is armed. Changing slots by cycling copies the remaining delay. CPU drivers have unlimited ammo and select slots directly. Only the current slot counts down. The rear energy command bypasses this check.

Normal cooldowns last 30 console ticks. Speed takes six and Outlaw’s special takes 120. A press on the last countdown step is ignored. The PC samples inputs at 60 Hz so a press can fall between console ticks.

Each car starts with two special rounds. The recharge routine compares the timer to the interval before incrementing it. The next tick after the listed interval adds a round. `--check` exercises the timing and cap for every car. The intervals come from `weapon_tables_init.c`.

| Cars | Capacity | Interval in seconds |
| --- | --- | --- |
| Flower Power, Minion | 5 | 30 |
| Hammerhead | 4 | 35 |
| Auger | 3 | 45 |
| Firestarter | 4 | 45 |
| Outlaw, Roadkill, Spectre | 5 | 45 |
| Club Kid | 5 | 50 |
| Mr. Grimm | 3 | 60 |
| Thumper | 4 | 60 |
| Axel, Darkside, Primeval, Sweet Tooth, Warthog | 5 | 60 |

### Special energy

See the [control table](README.md#special-energy-commands) for inputs and costs. `tests/commands.cpp` covers all four actions, timing boundaries, low energy, frozen inputs, the grounded-wheel gate, cooldowns, ammo and CPU targeting. `tests/input.cpp` exercises keyboard and SDL virtual gamepad sequences. The ice shell uses the corner colors from `vehicle_ice_draw.c` on the CAR triangles and quads. Normal, invisible, frozen and combined states were inspected on Warthog in Hollywood. OpenGL blending approximates the console draw order. The PC keeps the previous jump and rear-view shortcuts.

### Gamepad feedback

`contact_impulse.c` selects a preset from the rounded impulse magnitude. The PC uses the six thresholds from `buildWeaponImpulseThresholds` for Rev 1. The machine guns use preset 0. Forward volleys request feedback for each launch. Rear missiles skip the launch kick. A vehicle special requests its own preset using the original vehicle variant order. Direct contacts pulse the small motor, and destruction takes priority over other ramps.

`tests/rumble.cpp` checks timing, priority, the six bands, the out-of-range fallback, multi-shot recoil, rear fire, ramming, jump and turbo. The disc check verifies the special preset for every car. The Hollywood replay captures both motor channels from SDL’s virtual controller, including the destruction pulse and the stop on restart. Hardware intensity and wheel contact feedback remain unverified.

### Combat audio

`projectile_definitions.c` supplies the launch sample, pitch and volume. Power, Mortar and Minion’s center missile use volume 160. The other audible projectile variants use 128. Flower Power has a vehicle sample and skips the projectile sound. Machine guns replace the firing car’s previous gun sound at the new muzzle with volume 132. The launch sample follows the projectile's collision midpoint and stops when the sample or its owner ends.

`tracked_sound.c` varies burst pitch by the low byte of the vertical blank count minus 128. The PC uses its 60 Hz match counter, so the starting phase can differ. Both layers of a paired burst play at the origin. A ram uses sample 29 and eight times the relative travel for volume. A burning vehicle and each stationary fire own separate sounds. Turbo releases the vehicle sound. The individual ground sounds end with their fires.

`tests/audio.cpp` checks panning, distance falloff, rear phase, Doppler pitch, sample replacement, projectile motion, pitch variation, looping and priority with 25 sources. The rendered Hollywood rounds mix every stereo frame from the local VAB and CAR samples. The measured output reached the digital limit on about 0.32% of channel samples across the 27 rounds. The PC approximates the console arctangent, retains sample cursors outside the nearest 24 and uses linear interpolation. Comparison with console recordings and listening on hardware remain pending.

### Impact effects and trails

`projectile_init.c` and `rotation_columns.c` build three Q12 axes. The PC uses those columns for lateral steering, the model, projected shadows and both trail ribbons. `tests/projectile_render.cpp` checks a sloped turn, three transformed trail points and the two faces of each segment. The color increment is the integer channel value divided by the number of stored points. `tests/standard.cpp` checks that impact preserves the sampling phase through the 30-tick countdown.

Hollywood inspection covered Power, Freeze, Warthog, Minion, Primeval, Roadkill and Spectre. Additional close views covered Flower Power’s spin, Ricochet’s roll, the tumbling models and the sparks left by all three arcing shots. Roadkill and Primeval’s tumbling projectiles skip the colored ribbon in `drawTumblingProjectileModel`. `tests/projectile_render.cpp` checks the order and signed shifts of both rotations. Exact axis-aligned turns can still differ if the old side axis is parallel to the new direction. The PC supplies a perpendicular axis in that case.

`src/game/battle/particles.cpp` follows `burst_particle.c`, `scattered_effect_spawn.c`, `vehicle_explode.c` and `model_debris.c`. Sprite sets 1, 3 and 5 place the center half a sprite above the origin. The normal 12 fps request gives two console ticks per frame by integer division. Scattered sparks request 30 fps. Sweet Tooth’s trail uses the same sprite set at the slower rate. Napalm, Mortar and Roadkill scatter sparks using the TER width, including one per tick for the 30 ticks after impact. `tests/flight.cpp` isolates this countdown from ground fires and checks the last spark and cleanup. Turbo extinguishes a burning car with a silent smoke puff.

A new burst first appears after one movement tick. `update_burst_particle.c` checks its timer before incrementing it, so the normal sequence shows frame zero on updates one and two, then frame one on updates three and four. Position wraps at signed 16 bits. The billboard uses integer half sizes and a modulation value of 255 for the bright explosion layers or 64 for smoke and sparks, with 128 as neutral. `tests/bursts.cpp` checks the first and final frames, odd sizes, wraparound and both rates.

A local Linux harness compiled TM3Decomp’s burst initializer, update, drawing callback and entity list traversal as C. Across 6,720 synthetic bursts spanning all six sets, 661,920 updates matched for frame timing and removal. The 655,200 visible updates matched for position, frame, size and tint. The harness captured billboard arguments with sound disabled. It did not compare pixels. The rendered arsenal test separately reads back OpenGL pixels to check the near cutoff and whether a wall hides a burst. Hollywood inspection covered Rain impacts, Remote bursts, Napalm and the ground fires left behind.

Unit tests check the two trail rates, vertical offsets, impact sounds, wreck and debris bursts, smoke cleanup and extinguishing. Hollywood frame inspection covered Sweet Tooth, Rain, Napalm and a vehicle breakup. Particle random draws are independent of the driver simulation. Additive blending, sound mixing and random pitch still need comparison against console output.

### Projectile sprites

`entity_render.c` draws two crossed planes for Napalm and Freeze. Rain drops use a single plane. Each plane extends 400 units behind the head and spans 140 units. The PC rotates its corners with the Q12 projectile frame. Napalm and Rain first change texture on the third console tick, then every two ticks. Freeze holds the initial frame. Tests check the corners, frame timing and the drop direction after gravity. Hollywood side views covered all three in flight.

`updateMovingEffect` builds the Rain drop’s side vector from the horizontal part of the new velocity on every tick. A drop moving straight up or down has a visible head and a zero-width flame plane. A local check compared all nine rotation components over 12 ticks for four axial, four diagonal and one vertical launch. All 108 frames matched the disc routine. OpenGL inspection covered each direction over Hollywood. `tests/projectile_render.cpp` retains the axial and vertical cases.

### Rain

`projectile_init.c` offsets the center mount's direction upward by 1600 in Q12. `steering_projectile.c` levels it each tick. Homing Rain is a cheat in `vehicle_weapons.c`. A second press, direct hit or expiry splits the missile. The first press arms it, and the split spends one round. A direct hit deals 200 damage. Manual splits and CPU proximity tests use the previous complete step if triggered during an interpolated frame.

`projectile_fan.c` sends out six moving effects. `updateMovingEffect` in `entity_render.c` and the collision callback table distinguish these from direct hits. They trace once per console tick. A hit deals 800 scenery damage and creates a rising burst and an eight-second fire at the end of that step. Contact refreshes four seconds of burning. Turbo extinguishes it. The grid uses a strict sphere overlap for ignition. Launch recoil reaches all eight vehicle contacts.

For a level stationary car, the first 30 Hz step adds 73 units of height and 186 units of forward travel. After ten ticks the missile has climbed 392 units and traveled 1947 units forward. These are calculated reference values. A console capture is still pending.

`tests/rain.cpp` checks the first and tenth console steps, steering, held fire, manual split, all six launch velocities, full-step contact, scenery damage, landings, ignition, damage, extinguishing, cleanup, direct hits, timeout and rear launch. Side views in Hollywood showed all 16 vehicles launching Rain and leaving six fires. The chase view also showed the trail, split and falling effects.

`tm3_arsenal` repeats the solo launch for each car at Hollywood spawn zero, measuring from the center mount on the launch frame. With the suspension active, the current PC build gains 73 units after one tick and 390 after ten. The test presses fire again after 20 PC steps and checks that one round produces six drops and six fires. These measurements guard against a low launch across the roster. The stationary calculation above isolates the projectile from vehicle motion. The same test parks each car on its first landing. One second costs exactly 150 health and turbo stops the burn.

A local comparison ran the disc’s `initMovingEffect`, `updateMovingEffect` and map trace routines with the same starting points and velocities as the PC drops. All 246 landings agreed on the tick and the position supplied to the burst. This covered six directions on nine synthetic planes and four split times at each of Hollywood’s eight spawns. Across 5,303 steps the position and velocity matched, as did the rotation on airborne steps. The comparison intercepted damage, burst and removal calls. It did not simulate a complete console match. `tests/rain.cpp` keeps the first drop’s uphill, level and downhill contacts at ticks 16, 22 and 28.

`tests/projectile_render.cpp` checks the projected corners from `projectile_shadow.c` and the shadow draw range. Rain’s shadow tapers from 100 to 8 units over a length of 180. Sweet Tooth’s head casts a 128-unit square. Both were inspected from above in Hollywood. The depth buffer can clip the bottom of a burst against the ground.

### Burning and extinguishing

The original grid checks contacts from the previous tick. A vehicle flame has radius 60 at the car’s pivot. It can ignite another vehicle. Its own car keeps taking five damage per tick without extending the lifetime. A different flame refreshes the timer and schedules the computer driver’s turbo response. Repeated contacts do not interrupt damage or restart animation. Ground fires use half their sprite width as the radius.

The Rev 1 `updateSpriteEffect` routine requests removal on update 121 for the attached flame and 241 for a ground fire. Both emit 121 sparks, including the final update. Their first texture change is on update three. `tests/fire.cpp` checks these counts, the pivot, contact boundaries, vehicle-to-vehicle spread, damage during a refresh, lethal damage and voice cleanup.

Turbo and fast water contact both extinguish the car. `vehicle_wheel_update.c` checks the wheel contact speed against 0x601 on surfaces with the wheel sprite flag. The disc’s `gteVecLength` returns 1536 at an axial speed of 1541 and 1541 at 1542. Five further eligible ticks must pass before the same wheel can trigger again. Tests cover this threshold, a disabled material, an unsupported wheel and the rear contact order. The Hollywood arsenal test checks all four Warthog wheel sprites and sounds when water extinguishes fire before the next damage tick. Local OpenGL checks also covered Washington and North Pole water, which use sample 12. Hollywood water and Tokyo lava use sample 28. Tokyo’s kind 8 material produces red spray without extinguishing fire.

`vehicle_drive_update.c` extinguishes fire on the last paid turbo tick. `vehicle_frame.c` emits a separate silent size 100 smoke burst at the vehicle origin only while energy remains. Tests cover both events, CPU energy and the first visible smoke update for every car escaping Rain. OpenGL inspection covered a Hollywood water crossing and turbo escape.

A local Linux comparison compiled TM3Decomp’s `map_sprite_init.c`, `map_sprite.c`, `set_map_sprite_frame.c` and `game_random.c` with a fixed shade and a sound capture stub. All 923,160 checks matched across 33,390 simulated sprays, including initial dimensions, growth, frame timing, flipping, sound selection and expiry. The comparison starts with a supplied contact speed. Spray uses the PC particle random sequence so a visual change cannot alter CPU turbo delays or flame trajectories. Rotational wheel velocity, simultaneous contacts, random seed synchronization and exact depth ordering remain open.

## Vehicle specials

Sweet Tooth’s head passes through scenery. Its burst appears at the model position. The ring starts at the last segment midpoint, with debris 200 units above that point. On vehicle contact, `ring_projectile_update.c` applies the impulse, advances once more and then creates the ring. The ring deals the damage. `tests/specials.cpp` checks these positions separately for a second press, direct contact and expiry. Hollywood side views covered launch, manual detonation and ring expansion.

The initial disc test activates each of the 16 entries in `vehicle_special_handlers.c` and checks for sound events and finite motion. The second pass added individual synthetic checks in `tests/specials.cpp` and a dedicated Hollywood round for each car in `tests/arsenal.cpp`. Launch frames were inspected in solo Hollywood and with an opponent placed nearby in a separate local harness. All 16 still need comparison with console footage. The tests cover the listed behaviors. A successful round alone cannot establish damage or timing parity. The normal Hollywood match starts Warthog against Club Kid and Thumper.

| Car | Current behavior | Next comparison |
| --- | --- | --- |
| Auger | CAR face test, moving pivot, rotating hitbox, 15 damage per tick, release and spin-down | Independent contacts, release motion and hardware listening |
| Axel | Shock wave keeps the body offset, bank and forward speed at launch. Mesh, growth, single hit, lift and owner immunity tested | Ground alignment and clipping |
| Club Kid | Ground placement, rotating TER model, pull, pitch ramp and final shock wave | Suspended cars, impulse distribution and sound balance |
| Firestarter | 32 flames, delayed registration, repeated ignition and paired sprites tested | Simultaneous contacts and random sequence |
| Flower Power | Spinning flower, 340 damage and moving target guidance tested | Compare turns near impact |
| Mr. Grimm | Unguided skull and 1000 damage tested | Console burst scale |
| Hammerhead | Forward and reverse Q12 launch, sloped closing travel, physical contact and once per target tested | Compare launch distance and suspension travel |
| Minion | Raised Freeze and three missiles. Sloped and rear launch positions tested | Spread and tracking |
| Outlaw | Multiple ribbons, wall penetration, range cutoff, repeated damage and initial lift tested | Loop balance and visual alignment |
| Roadkill | Tumbling projectile, pitch, direct contact and blast ring tested | Compare ring falloff on slopes |
| Spectre | Direct hit beyond wall tested | Tracking and impact effect |
| Sweet Tooth | Alternating CAR parts, manual burst, wall traversal, delayed contact and expiry tested | Compare launch pose and blending on console |
| Thumper | 15 waves, launch roll, grid contacts, Q12 push and depth bias tested | Clipping and blend precision at grazing angles |
| Warthog | Three mounts with red, white and blue trails. Volley and age damage tested | Spread and individual steering |
| Darkside | Freeze plus forward stream. Sloped launch, timing and both statuses tested | Spacing during moving turns |
| Primeval | Three unmodified mounts, tumbling and rear tracking tested | Compare volley separation during turns |

### Ramming and contact specials

The port rounds both body origins at each end of a 30 Hz interval. As in `vehicle_pair_collision.c`, it subtracts the two displacements, projects the signed 16-bit result onto the Q12 line between the cars and takes the absolute value after the shift. Each car takes damage according to the other car’s attack coefficient and its own damage scale. The same projection drives the crash sound and rumble. After two 60 Hz steps apart, the pair can deal damage again.

`tests/contact.cpp` covers the two-step interval, glancing hits, shared movement and the first impact during a drill capture. Auger suppresses separation while holding the target. Initial ram damage still applies. `tests/match.cpp` checks sustained contact and `tests/rumble.cpp` checks the signed shift, midpoint and feedback preset.

`drill_contact.c` tests which face a ray from the center of the unscaled CAR bounds reaches first. Ties favor the Z face. Once Auger catches a car, `vehicle_drill.c` places its center at the high-detail part 4 pivot and rotates its previous orientation about Auger’s forward axis. `src/game/battle/fixed.cpp` follows the half-angle quaternion products and rebuilds the basis from the forward column. The PC checks all eight scaled contact paths against the map. On roads the PC lifts the whole chassis vertically so a slope cannot slide the target away from the pivot. Walls constrain lateral travel. The chassis interpolates back to the suspension orientation after release. The console has independent contact motion.

`tests/contact.cpp` checks an asymmetric capture, a shot hitting a rotated corner, the target’s moving gun mount, release on owner death, road clearance and a fall surface. `--check` places Club Kid in front of Auger in Hollywood and drives through a turn. The test checks the horizontal pivot and 15 damage per tick for all 60 ticks (900 total). In this setup the cars separate and touch again after release. The test checks the damage from each new impact against the relative travel encoded in the crash volume and the two CAR damage coefficients. After the turn and second impact, at least three wheels must support the car for six consecutive PC steps within two seconds of release. Side views covered capture, turning and separation.

Hammerhead uses the signed forward column for the initial contact impulse and both travel tests in `lunge_hit.c`. The first test requires forward travel along the lunge direction. The second requires closing on the other vehicle along that axis. A successful lunge deals 600 damage once per opponent. Ram damage is separate. Tests cover both directions, a faster target and an uphill approach. A Hollywood side view showed the lunge and subsequent separation.

### Hollywood impact checks

A local harness used the disc's Hollywood models and placed a stationary opponent 1100 units ahead. It advanced combat without moving either car. The table records observed health loss in the PC build. The test isolates the projectile and impact graphics from steering and ramming.

| Special | Damage observed | Visual check |
| --- | --- | --- |
| Flower Power | 340 | Flower model and impact burst |
| Mr. Grimm | 1000 | Skull and impact burst |
| Minion | 1400 | Staggered impacts and Freeze |
| Primeval | 1540 | Three projectiles and overlapping bursts |
| Spectre | 400 | Green trail and impact burst |

Roadkill’s projectile passed over a stationary target at 1500 units. At 3450 units, the ground impact produced a ring that dealt 319 damage in this setup. The separate point-blank test in `tests/specials.cpp` checks 700 direct damage before the ring expands.

### Volley positions

`vehicle_spawn_callbacks.c` applies a rotated 200-unit offset to Minion’s Freeze shot. Primeval calculates the same offset and launches from the unmodified mounts. `tests/specials.cpp` checks the center positions on a slope with both aim directions. A side camera in Hollywood confirmed the separation for Minion and the normal launch height on Primeval and Darkside. Darkside’s stream still follows the front of the truck during a rear Freeze launch.

### Vortex and sustained sounds

The vortex pulls opponents within 2048 units. The owner is immune until the final expanding ring. `tests/specials.cpp` checks the first and last growth steps, pitch, delayed damage, owner contact and cleanup. In Hollywood, visual checks covered growth, rotation, the transition to the burst and the effect on Club Kid. The same pull reaches all eight contacts. The response depends on each contact’s mass and spring forces.

`tests/audio.cpp` checks cursor continuity through a pitch change, loop wrap, explicit stop and one-shot playback. The combat tests cover the transition to silence for Auger, Club Kid and Outlaw. Hardware listening checks are pending.

### Radar and Eye

Tokyo’s mode 1 grid entity aims at the nearest vehicle other than the first Radar carrier. The beam launches from the first kind 2 target and keeps its original direction. Egypt’s Eye uses the same beam aimed at a ground marker. Only the second press launches it. Opponents can drive over the marker without setting it off.

`tests/beams.cpp` checks the dish, marker, ammo, contact, terrain stop, destruction, timer and sound cleanup. The leading segment burns vehicles and deals 800 direct damage. The trail behind it is visual. A surface hit starts a fire and shock wave unless a non-destructible face uses material kind 7. The test also checks a diagonal shot, both rotated edges, signed coordinate wrap, the global launch sample and the quieter sound that follows the beam.

`grid_entity_update.c`, `map_target_strip.c` and `map_strip_init.c` rebuild the Q12 rotation columns before launch. Each 30 Hz advance uses a second signed shift in `map_strip_update.c`. The strip is drawn in halves with shared integer seams, checked by `tests/projectile_render.cpp`. On leaving the tile grid or vertical range without hitting a face, the beam encounters the map’s last material. This is surface 7 in all 11 Rev 1 world files.

The TER texture for each beam segment runs along V and across decreasing U. Reconstructing it from two opposite corners left gaps in the beam. `tests/projectile_render.cpp` now checks all four corners on both halves of a split beam. OpenGL inspection showed continuous strips for Radar in Tokyo and Eye in Egypt.

The solo `--check` fixtures use spawn zero and the disc pickups. Radar stops after 20 ticks and Eye after 25, each leaving one ground fire. Offscreen inspection covered a Tokyo test opponent, the Egypt marker, both beams and the impact effects. Sound levels and screen tint need comparison with retail.

### Electrical effects

`tests/arcs.cpp` covers multiple targets, re-entry, idle ribbons, expiry, driver death and the two map variants. Outlaw connects within 2048 units using the largest component plus half the middle and a quarter of the smallest. The map variants can catch the player who triggered them. Spaceship reaches 6144 units and Lightning reaches 8192. A new target must be below a map node.

`--check` loads the actual map pickups into an isolated inventory and tests activation and expiry. A separate local harness placed cars close to the nodes. Visual checks covered Outlaw in Hollywood, Spaceship in Hangar 18 and Lightning in CKSHOUSE. The disc check also hits the scenery with gunfire to release and collect all 32 linked pickups, including Spaceship, Eye and Lightning. It places a car at each pickup for collection. Driving routes remain unverified.

### Streams and waves

Firestarter and Darkside sample the center mount at activation and jitter the local forward position on each emission. The emitter spawns before comparing its old age with 30, so it emits 32 flames. If the car leaves the roster, one last flame uses the cached transform. Thumper emits 15 waves and stops immediately when the owner disappears. The PC uses vehicle death as the signal for roster removal.

`scratchpad_entity_update.c` checks the previous collision grid first. A new segment waits one tick to move, test terrain and register its midpoint. It can hit cars on the following tick. Each segment can register 16 times. A flame deals four direct damage with no credited attacker and refreshes the burn before the current turbo input. A wave deals 16 damage and applies the saved forward column scaled by 128. Both can hit multiple cars and repeat during overlap. The contact radius is the larger of half the step length and the initial extent, 80 for flames or 100 for waves.

`tests/streams.cpp` checks emission, movement, collision timing, owner loss, slope changes, strict tangency, scenery, turbo, CPU reaction and fatal contact. The flame draws at the midpoint and endpoint. Thumper’s 100 by 40 quad widens by 32 and loses four tint units per tick. Its last registered position still deals damage at zero tint. `tests/billboard_depth.cpp` checks the OpenGL near cutoff and the 64-bucket wave bias against a wall. The Hollywood arsenal test fires all three specials at a moving opponent. Local frame inspection covered emission, contact, Darkside’s Freeze and fade.

Three more Hollywood matches start the CPU 425 units from an idle Club Kid. Each driver must select and emit its own special, register segments for collision and defeat the player through both respawns. Local OpenGL checks covered all three CPU attacks. A separate sweep ran the same matchups at 425, 806, 1,200, 1,900 and 2,700 units. All 15 finished within six minutes. Thumper previously stalled at the closest start. Changing the targeting calculation changed that encounter, and blocked routes elsewhere can still strand an opponent.

Native Linux checks compiled TM3Decomp’s emitter, transform, animation and entity list routines with supplied vehicle poses, fixed-point math helpers and an unobstructed map. Across 87,500 ticks, 629,663 segment states matched for position, midpoint, age, width, texture frame, contact radius and tint. A separate comparison ran the original collision grid and both contact callbacks against 300,000 single-target cases. All results matched, including 69,807 hits. It captured the damage, burn request and impulse before vehicle physics. Simultaneous emitter ordering, full-match random state and console blending remain open.

### Recoil and knockback

`vehicle_contact_setup.c` computes the acceleration scale from each contact mass. `motion_step.c` rounds the signed product for each axis. The Rev 1 cars have four wheel contacts of mass 256 and four upper contacts of mass 128. The same impulse changes the upper contacts’ speed twice as much. The PC keeps the mass-weighted motion in the driver and applies the 28 spring forces to the relative motion. Height, pitch, roll, mounts and the collision box follow the upper face. Independent tire friction and wall response remain open.

`tests/launcher.cpp` checks unequal masses, opposite signs at a rounding boundary and fractional recoil applied once per volley. `tests/response.cpp` checks the first two ticks of a Power hit, mount travel, separate gun velocities after a side impact, rear placement, wheel support, repeated hits, equal masses and respawn. `--check` loads all 16 CAR models and verifies that forward, vertical and diagonal hits settle on level ground.

Side views in Hollywood showed Power pushing a car forward after 800 damage and Ricochet lifting it after 400 damage. The Rain check covered recoil, climb, a second press and the airborne split. These captures used a stationary opponent placed in front of Warthog.

## Running checks

Use the [build and data instructions](README.md). Run `ctest --test-dir build --output-on-failure` with `TM3_DATA` set for synthetic tests, media checks and full Hollywood rounds. Run `./build/tm3_replay --render` to check sampled frames through victory, defeat and restart. The replay covers attacking, coasting and idle play with the default roster and unmodified inventories.

`./build/tm3_arsenal --render` samples frames in 27 more complete Hollywood matches. The player uses only machine guns in the first match. The next ten start Warthog with one of the standard items selected and at least one round. The last 16 use each vehicle’s normal special inventory. The test checks activation, ammo use, finite motion, arena bounds and match completion within six simulated minutes. If the test driver remains within 600 units of one position for ten seconds while pursuing a distant opponent, it backs out and turns. The test accepts wins and losses. Radar, Eye, Spaceship and Lightning are outside this test.
