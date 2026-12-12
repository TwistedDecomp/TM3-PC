# Hollywood deathmatch

The first playable match should launch into Hollywood on Linux, allow combat with computer drivers, end with a win or loss and restart without relaunching. The reference is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59) and the US Rev 1 disc. See [README.md](README.md) for setup, controls and source mappings.

## Progress

| System | Available | Remaining work |
| --- | --- | --- |
| Driving | CAR ratios and contact dimensions, four terrain probes, material friction, wheel travel, ramp launches, jumps, wall sliding | Match contact forces and handling against retail |
| Vehicle life | CAR health, damage, repairs, damaged meshes, reserve lives, ram and projectile damage, destruction bursts and five-second respawn | Part debris and exact impulses |
| Combat and pickups | Health, ammo and turbo pickups, inventory, firing, special volleys and impact effects | Remaining specials, item behavior and linked pickups |
| Opponents | Two CPU drivers, directed navigation, pursuit, obstacle recovery, CAR action weights | Tactical driving and pickup routing |
| Level | Textured Hollywood terrain, sign destruction, both teleporters, 27 billboard effects | Original fragment motion, phase and blend details |
| Presentation | Four views, rear view, radar, target health, status and inventory panels, CD music, engine, pickup and battle samples | Status effects, trails and audio balance |
| Match | Hollywood win, loss, reserve lives and restart | Retail timing and presentation |
| Verification | Synthetic physics, SDL virtual gamepad, keyboard and virtual-pad matches, media checks and offscreen OpenGL | Physical pad and listening tests |

## Physics notes

The simulation runs at 60 Hz. The jump uses one 30 Hz impulse along the car's up axis. J and D-pad down provide direct access while the original command sequence is pending. Terrain collision uses the material index stored in each face and the corresponding surface kind. A reduced chassis model combines four wheel springs and sweeps the body corners. The original simulates eight contact points and 28 spring pairs. Rollover, precise slip and suspension coupling still differ.

The media check drives Warthog for ten seconds from every Hollywood spawn with steering and a jump request. Synthetic tests cover spring settling, takeoff, landing, partial contact, ice, fatal surfaces, ramp exits and a glancing wall impact.

## Vehicle state and inventory

Normal difficulty uses CAR health rows 1 and 2 for the player and computer drivers. The renderer switches to the second geometry range below half health. Falls and vehicle impacts apply damage. Tests inject nonlethal hits, healing and repeated deaths. Reserves start at two. Manual spawn changes reset solo preview state.

Hollywood has 33 unlinked pickup records. The right panel shows the selected slot, quantity and rotating terrain model. The model projection is approximate. The inventory supports collection, selection and firing. Health timers use the normal difficulty multiplier. Linked items become available when their owning object reaches its empty state. Multi-stage and deferred transitions outside Hollywood are pending.

## Hollywood opponents

The TER stores 72 navigation nodes and 260 directed edges in two height regions. Drivers use the authored route costs and arrival distances, visibility tests, prediction and steering. The pursuit controller currently uses terrain traces in place of the original navigation slot tests. It can still get stuck in tight turns. Contact resolution uses oriented footprints, relative speed and CAR damage multipliers. The player has two reserves, and the two opponents have one car each. The starting lineup is fixed for testing with Outlaw as a substitute when needed.

The media test checks that both drivers approach Warthog and cause damage. Unit tests exercise weighted paths, sustained contacts, victory, defeat and roster reset. The Hollywood replay uses the same controls as the application and exercises both outcomes and restart.

## Combat

Machine guns alternate sides. The selected slot uses a shared cooldown. Direct hits use swept segments against terrain and oriented vehicle bounds. Computer drivers select attacks from the per-car and world probability tables. Rendering reads the textured projectile mesh and burst sequences from TER data. The mixer plays VAB effects with approximate distance attenuation.

Warthog fires a triple volley with age-dependent damage. Spectre, Mr. Grimm, Roadkill, Flower Power, Minion and Primeval have partial special attacks. Other vehicle specials are pending. Use Tab or Y to switch slots if the selected special is unavailable. Steering, recoil, mount offsets, area effects, shot visuals, freezing, burning, remote detonation and special regeneration still differ from the console. Rain currently behaves as a single projectile. The combat replay covers the default Warthog lineup.

## Hollywood scenery

The map has one destructible entry. The sign uses a 50-point threshold, twelve packet references and one collision face. The port hides the associated near-detail geometry, disables its collision, scatters fragments and restores everything on restart. Fragments currently separate by triangle. The two transform triggers read position, heading, radius and destination from the TER. Billboards use camera-facing quads and approximate additive blending.

The media check shoots the sign, verifies collision before and after destruction and after restarting, then tests both teleport destinations, orientation and velocity reset.
