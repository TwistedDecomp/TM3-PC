# Hollywood deathmatch

The first playable match should launch into Hollywood on Linux, allow combat with computer drivers, end with a win or loss and restart without relaunching. The reference is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59) and the US Rev 1 disc. See [README.md](README.md) for setup, controls and source mappings.

## Progress

| System | Available | Remaining work |
| --- | --- | --- |
| Driving | CAR ratios and contact dimensions, four terrain probes, material friction, wheel travel, ramp launches, jumps, wall sliding | Match contact forces and handling against retail |
| Vehicle life | CAR health, damage, repairs, damaged meshes, reserve lives, ram damage and five-second respawn | Projectile damage and destruction effects |
| Combat and pickups | Health, ammo and turbo pickups, inventory limits, cycling and timers | Combat and linked pickups |
| Opponents | Two CPU drivers, directed navigation, pursuit, obstacle recovery | Weapon choice, tactical driving and pickup routing |
| Level | Textured Hollywood terrain, background and collision | Interactive and destructible objects |
| Presentation | Four views, rear view, radar, target health, status and inventory panels, CD music, engine and pickup samples | Effects and battle sounds |
| Match | Hollywood win, loss, reserve lives and restart | Verify full combat rounds |
| Verification | Synthetic physics, SDL virtual gamepad, media checks and offscreen OpenGL | Full matches using keyboard and gamepad |

## Physics notes

The simulation runs at 60 Hz. The jump uses one 30 Hz impulse along the car's up axis. J and D-pad down provide direct access while the original command sequence is pending. Terrain collision uses the material index stored in each face and the corresponding surface kind. A reduced chassis model combines four wheel springs and sweeps the body corners. The original simulates eight contact points and 28 spring pairs. Rollover, precise slip and suspension coupling still differ.

The media check drives Warthog for ten seconds from every Hollywood spawn with steering and a jump request. Synthetic tests cover spring settling, takeoff, landing, partial contact, ice, fatal surfaces, ramp exits and a glancing wall impact.

## Vehicle state and inventory

Normal difficulty uses CAR health rows 1 and 2 for the player and computer drivers. The renderer switches to the second geometry range below half health. Falls and vehicle impacts apply damage. Tests inject nonlethal hits, healing and repeated deaths. Reserves start at two. Manual spawn changes reset solo preview state.

Hollywood has 33 unlinked pickup records. The right panel shows the selected slot, quantity and rotating terrain model. The model projection is approximate. The inventory can collect and select items, but firing, special regeneration and vehicle-specific effects are pending. Health timers use the normal difficulty multiplier. Linked items in other worlds stay hidden.

## Hollywood opponents

The TER stores 72 navigation nodes and 260 directed edges in two height regions. Drivers use the authored route costs and arrival distances, visibility tests, prediction and steering. The pursuit controller currently uses terrain traces in place of the original navigation slot tests. It can still get stuck in tight turns. Contact resolution uses oriented footprints, relative speed and CAR damage multipliers. The player has two reserves, and the two opponents have one car each. The starting lineup is fixed for testing with Outlaw as a substitute when needed.

The media test checks that both drivers approach Warthog and cause damage. Unit tests exercise weighted paths, sustained contacts, victory, defeat and roster reset. Firing is still pending, so a round decided by impacts alone can take a long time.
