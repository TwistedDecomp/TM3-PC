#include "game/battle/combat.hpp"
#include "test.hpp"
#include <algorithm>
using namespace tm3;

void testBeams() {
    Scene s;
    s.models.resize(3);
    for (auto& car : s.models)
        car.extent = {50, 120, 110};
    s.beamTint = {255, 120, 120};
    s.radarDish.resize(3);
    s.radarPivot = {0, 60, 0};
    s.targets = {{{0, 0, 500}, 3, 0}, {{0, 60, 0}, 2, 0}, {{500, 0, 0}, 2, 0}};
    Combat c;
    std::array<Driver, 3> cars;
    auto& carrier = cars[0];
    auto& near = cars[1];
    auto& far = cars[2];
    auto setup = [&](int slot) {
        c = {};
        cars = {};
        carrier.position = {0, 0, 750};
        carrier.inventory.ammo.fill(0);
        carrier.inventory.ammo[slot] = 2;
        carrier.inventory.selected = slot;
        near.model = 1;
        near.position = {500, 0, 0};
        far.model = 2;
        far.position = {0, 0, -1900};
    };
    auto step = [&](int count) {
        while (count--) {
            c.beginFrame();
            c.update(s, cars);
        }
    };
    auto press = [&]() {
        Controls u;
        u.secondary = true;
        c.fire(s, cars, 0, {});
        c.fire(s, cars, 0, u);
    };
    setup(Radar);
    carrier.position = {0, 0, 20};
    carrier.inventory.selected = Fire;
    step(2);
    expect(c.radarDish.forward == glm::ivec3(4102, 0, 0),
           "dish excludes carrier even if Radar is unselected");
    carrier.inventory.selected = Radar;
    carrier.position = {0, 0, 750};
    press();
    expect(c.beams.size() == 1 && c.beams.front().start == vec3(0, 60, 0) &&
               carrier.inventory.ammo[Radar] == 1 && c.sounds.size() == 2,
           "Radar launches at first map target");
    expect(c.sounds.front().volume == 160 && c.sounds.front().pitch == 0x49c &&
               c.sounds.back().pitch == 0x51c && c.sounds.back().kind == SoundKind::Global,
           "Radar plays a quieter tracked sound and a global launch sample");
    auto voice = c.sounds.front().voice;
    step(2);
    expect(c.beams.front().end == vec3(997, 60, 0) && near.vitals.health == 3296 &&
               near.playerHits == std::vector<int>{800} && near.burnTicks == 121 &&
               c.beamTint == vec3(243, 108, 108),
           "leading half-length sphere ignites and inflicts 800 damage");
    near.position = {0, 0, 2500};
    far.position = {500, 0, 0};
    step(2);
    expect(far.vitals.health == 4096 && c.beams.front().end.x == 1994, "trail is inert");
    far.position = {0, 0, -500};
    step(2);
    expect(c.radarDish.forward.z == 4102 && c.beams.front().end.x == 2991,
           "dish re-aims without bending an active beam");
    step(60);
    expect(c.beams.front().end.x == -32635, "signed 16-bit endpoint after 33 steps");
    step(26);
    expect(c.beams.size() == 1 && c.beamTint == vec3(0), "fade before last tick");
    step(2);
    expect(c.beams.empty() && voice &&
               std::any_of(c.sounds.begin(), c.sounds.end(),
                           [&](auto& e) { return e.voice == voice && e.sample == 14 && !e.pitch; }),
           "expiry and sound stop");
    expect(near.burnVoice && near.burnVoice != voice && c.sounds.front().voice == near.burnVoice &&
               c.sounds.front().position == near.pivot(s) && c.sounds.front().pitch == 1400,
           "the victim's fire continues independently of the beam");

    setup(Radar);
    near.position = {371, -79, -452};
    step(2);
    press();
    expect(c.radarDish.forward == glm::ivec3(2580, 549, 3143) &&
               c.beams.front().step == vec3(627, -133, -764) &&
               c.beams.front().left == vec3(-199, 0, -162) && c.beams.front().right == vec3(198, 0, 163),
           "Radar shifts each velocity component and rotates both strip edges independently");

    setup(Radar);
    s.missingTiles.set(33 * 64 + 32);
    press();
    step(2);
    expect(c.beams.size() == 1, "first step stays on the launch tile");
    step(2);
    expect(c.beams.empty() && c.fires.empty() && c.specials.empty(),
           "beam stops at a missing tile without crossing back through the level");
    s.missingTiles.reset();
    expect(!traceMapSegment(s, {}, {0, -16384, 0}).found &&
               traceMapSegment(s, {}, {0, -16385, 0}).surface == 7,
           "map limit includes the final vertical unit");
    setup(Radar);
    s.collision.push_back(
        {{0, 0, 1},
         {{{-900, -500, -480}, {900, -500, -480}, {900, 500, -480}, {-900, 500, -480}}},
         4,
         7});
    press();
    step(2);
    expect(c.beams.empty() && c.fires.empty() && c.specials.empty() && c.beamTint == vec3(0),
           "material seven stops beam");
    setup(Radar);
    s.objects.resize(1);
    s.objects[0].frames[0].threshold = 800;
    s.collision[0].entry = 0;
    press();
    step(2);
    expect(s.objects[0].destroyed() && !c.beams.empty() && c.fires.size() == 1 &&
               c.specials.at(0).owner == -1 && c.specials.at(0).texture == 5 &&
               c.specials.front().radial == 3072,
           "entry damage takes precedence over surface stop");
    s.collision.clear();
    s.collision.push_back(
        {{0, 1, 0}, {{{-3000, 0, 3000}, {3000, 0, 3000}, {3000, 0, -3000}, {-3000, 0, -3000}}}, 4});
    setup(Eye);
    carrier.yaw = glm::radians(90.f);
    press();
    expect(c.active(0, Eye) && carrier.inventory.ammo[Eye] == 2 && c.beams.empty(),
           "Eye first press arms");
    auto marker = c.shots.front().position;
    expect(marker == vec3(-110, 4, 750), "marker follows road behind car");
    near.position = marker;
    carrier.position = {2500, 0, 1000};
    step(10);
    expect(c.active(0, Eye), "opponent cannot trigger Eye by touch");
    press();
    step(1);
    expect(!c.active(0, Eye) && carrier.inventory.ammo[Eye] == 1 && c.beams.size() == 1 &&
               c.beams.front().step == vec3(-145, -73, 983),
           "second press targets stored marker");
    step(3);
    expect(near.burnTicks && near.vitals.health <= 3296 && !c.fires.empty(),
           "beam reaches marker and ignites ground");
    setup(Eye);
    press();
    carrier.vitals.health = 0;
    step(1);
    expect(c.shots.empty() && c.beams.empty() && c.specials.empty(),
           "owner death clears marker without blast");
}
