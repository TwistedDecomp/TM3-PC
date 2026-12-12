#include "game/battle/contact.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/projectile_contact.hpp"
#include "game/battle/vehicle_frame.hpp"
#include "test.hpp"

using namespace tm3;
void testContactSpecials() {
    Scene s;
    s.models.resize(2);
    auto& drill = s.models[0];
    drill.name = "AUGER";
    drill.bounds = {{-25, 0, -100}, {75, 120, 100}};
    drill.extent = {75, 120, 100};
    drill.parts.push_back({0, 0, {}, 4, {5, 85, -110}});
    s.models[1].extent = {60, 120, 110};
    s.models[1].mounts[1] = {40, 60, -100};
    std::array<Driver, 2> cars;
    auto& a = cars[0];
    auto& b = cars[1];
    b.model = 1;
    Combat c;
    c.fire(s, cars, 0, {.secondary = true});
    b.position = {-55, 0, -130};
    expect(!contactAttack(s, a, b, c.specials), "asymmetric CAR bounds reject off-axis capture");
    b.position = {90, 0, -130};
    expect(contactAttack(s, a, b, c.specials), "equal face fractions prefer the front");
    auto tick = [&]() {
        for (int i = 0; i < 2; ++i) {
            c.beginFrame();
            c.update(s, cars);
        }
    };
    tick();
    auto frame = VehicleFrame(b);
    expect(frame.right == glm::ivec3(3044, 2741, 0) && frame.down == glm::ivec3(-2741, 3044, 0) &&
               frame.forward == glm::ivec3(0, 0, 4096),
           "first 478-unit drill rotation uses the Q12 quaternion");
    expect(b.pivot(s) == vec3(5, 85, -110) && b.bodyOrigin() == vec3(-36, 41, -110) &&
               mountPosition(s.models[1], b, Mount::Right) == vec3(33, 59, -210),
           "target center and gun mount follow CAR part four");
    auto hit = traceVehicles(s, cars, 0, {80, -85, -100}, {80, -85, 320}, 210);
    expect(hit.index == 1, "rotated target presents its corner beyond the upright box");
    a.position.x += 100;
    tick();
    expect(b.pivot(s) == vec3(105, 85, -110) && b.vitals.health == 4066, "moving drill carries victim");
    a.vitals.damage(9999);
    tick();
    expect(c.specials.empty() && b.drillPose && !b.drillPose->held && b.vitals.health == 4066,
           "owner destruction releases the victim");
    for (int i = 0; i < 15; ++i)
        tick();
    expect(!b.drillPose && b.bodyOrigin() == b.position, "recovered chassis and model agree");

    // A swept wheel crosses the road as the body turns onto its side.
    s.collision.push_back(
        {{0, 1, 0}, {{{-500, 0, 500}, {500, 0, 500}, {500, 0, -500}, {-500, 0, -500}}}, 4});
    drill.parts[0].origin.y = 40;
    for (int surface : {0, 7}) {
        c = {};
        cars = {};
        b.model = 1;
        b.position = {0, 0, -130};
        s.collision[0].surface = surface;
        c.fire(s, cars, 0, {.secondary = true});
        expect(contactAttack(s, a, b, c.specials), "capture above road");
        tick();
        if (surface == 7)
            expect(b.fallen && !b.vitals.alive(), "drill contact with fall surface");
        else {
            auto corner = upperContacts(s.models[1], false)[1];
            corner.y = 0;
            expect(b.vitals.alive() && VehicleFrame(b).world(corner).y <= 0 && b.pivot(s).y > 40,
                   "rotating wheel contact lifts the captured body above the road");
        }
    }
    c = {};

    // The driver advances along a rising slope even when the horizontal
    // component alone would fail the closing test.
    cars = {};
    b.model = 1;
    a.up = {0, .8f, .6f};
    a.travel = {0, 8, 1};
    c.specials.push_back({Effect::Lunge, 0, {}, 120});
    b.travel = {0, 9, 0};
    contactAttack(s, a, b, c.specials);
    expect(b.vitals.health == 4096, "faster uphill target escapes");
    b.travel = {};
    contactAttack(s, a, b, c.specials);
    expect(b.vitals.health == 3496, "Hammerhead uses the slope of its forward axis");
}
