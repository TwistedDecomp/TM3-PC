#include "game/battle/combat.hpp"
#include "game/battle/fixed.hpp"
#include "test.hpp"

using namespace tm3;

void testRings() {
    // SquareRoot0 discards low bits before the lookup. A floating point
    // length would return 1200 here, changing the damage and both impulses.
    expect(squareRoot0(0) == 0 && vectorLength({0, 0, 1200}) == 1193 &&
               vectorLength({65536, 3, -4}) == 5,
           "ring distance uses the GTE input widths and integer root");
    Scene s;
    s.models.front().extent = {60, 120, 100};
    std::array<Driver, 5> cars;
    Combat combat;
    SpecialEffect ring{Effect::Blast, 0, {0, 60, 0}, 40};
    cars[1].position = {514, 0, 0};
    cars[2].position = {1200, 0, 0};
    cars[3].position = {0, 0, -2048};
    cars[4].position = {2500, 0, 0};
    cars[4].vitals.health = 3000;
    auto advance = [&](int ticks) {
        for (int i = 0; i < 2 * ticks; ++i)
            advanceRing(combat, s, cars, ring);
    };
    advance(1);
    expect(ring.radius == 384 && cars[0].vitals.health == 4096 - 997 && cars[0].velocity.y > 0 &&
               cars[0].velocity.x == 0,
           "Remote center takes full damage and pure lift");
    expect(cars[1].vitals.health == 4096, "tangent spheres do not overlap");
    advance(2);
    auto& target = cars[2];
    expect(cars[1].vitals.health < 4096 && target.vitals.health == 4096 - (997 - 997 * 1193 / 2048),
           "ring damage uses pivot distance");
    expect(target.velocity.x > 0 && target.velocity.y > 0 && target.velocity.z == 0,
           "ring combines radial and vertical impulse");
    auto velocity = target.velocity;
    advance(17);
    expect(ring.radius == 3072 && target.velocity == velocity && cars[0].vitals.health == 3099,
           "late growth and one contact per driver");
    expect(cars[3].vitals.health == 4096 && cars[3].velocity == vec3(0), "zero falloff at 2048");
    expect(cars[4].vitals.health == 3000 - (997 - 997 * 2495 / 2048) && cars[4].velocity.x < 0 &&
               cars[4].velocity.y < 0,
           "signed ring falloff past 2048");
    ring = {Effect::Blast, 0, {0, 60, 0}, 40};
    cars[4].vitals.health = 4095;
    advance(20);
    expect(cars[4].vitals.health == 4096, "signed contact cannot exceed max health");
}
