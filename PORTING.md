# Hollywood deathmatch

The first playable match should launch into Hollywood on Linux, allow combat with computer drivers, end with a win or loss and restart without relaunching. The reference is [TM3Decomp cc15ff0](https://github.com/TwistedDecomp/TM3Decomp/tree/cc15ff05ef60174dbf9546bb3d01bd08670b6b59) and the US Rev 1 disc. See [README.md](README.md) for setup, controls and source mappings.

## Progress

| System | Available | Remaining work |
| --- | --- | --- |
| Driving | CAR ratios and contact dimensions, four terrain probes, material friction, wheel travel, ramp launches, jumps, wall sliding | Match contact forces and handling against retail |
| Vehicle life | Recovery after falling off the map | Damage, destruction, respawn and vehicle impacts |
| Combat and pickups | Turbo placement, refill, rotation and respawn | Other pickups, inventory and combat |
| Opponents | Spawn points | Multiple cars, navigation, targeting and driving |
| Level | Textured Hollywood terrain, background and collision | Interactive and destructible objects |
| Presentation | Four views, rear view, speed and turbo panel, CD music, engine and pickup samples | Health, lives, radar, inventory, effects and battle sounds |
| Match | Single driver preview | Rules, outcome and restart |
| Verification | Synthetic physics, SDL virtual gamepad, media checks and offscreen OpenGL | Full matches using keyboard and gamepad |

## Physics notes

The simulation runs at 60 Hz. The jump uses one 30 Hz impulse along the car's up axis. J and D-pad down provide direct access while the original command sequence is pending. Terrain collision uses the material index stored in each face and the corresponding surface kind. A reduced chassis model combines four wheel springs and sweeps the body corners. The original simulates eight contact points and 28 spring pairs. Rollover, precise slip and suspension coupling still differ.

The media check drives Warthog for ten seconds from every Hollywood spawn with steering and a jump request. Synthetic tests cover spring settling, takeoff, landing, partial contact, ice, fatal surfaces, ramp exits and a glancing wall impact.
