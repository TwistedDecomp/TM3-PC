#include "game/battle/combat.hpp"
#include "game/battle/impact.hpp"
#include "test.hpp"
using namespace tm3;
void testSpecials() {
    Scene s;
    s.models.resize(2);
    for (auto& model : s.models) {
        model.extent = {60, 120, 110};
        model.mounts = {{{-40, 60, -55}, {40, 60, -55}, {0, 60, -100}}};
    }
    Combat combat;
    std::array<Driver, 2> cars;
    auto& owner = cars[0];
    auto& target = cars[1];
    auto start = [&](const char* name, bool rear = false, vec3 up = {0, 1, 0}) {
        combat = {};
        cars = {};
        owner.up = up;
        target.model = 1;
        target.position = {0, 0, -800};
        s.models[0].name = name;
        Controls input;
        input.secondary = true;
        input.lookBack = rear;
        combat.fire(s, cars, 0, input);
        expect(!combat.sounds.empty(), "special sample");
        expect(owner.inventory.cooldown() == (s.models[0].name == "OUTLAW" ? 240 : 60),
               "special cooldown");
    };
    auto advance = [&](int frames) {
        while (frames--) {
            combat.beginFrame();
            combat.beforeVehicles(s, cars);
            combat.update(s, cars);
        }
    };
    auto contact = [&]() { return resolveImpact(s, owner, target, true, combat.specials); };
    start("AUGER");
    unsigned drill = combat.sounds.at(0).voice;
    expect(drill && drill == owner.parts.drillVoice, "drill starts tracked playback");
    target.position = {80, 0, -10};
    expect(contact() && combat.specials.front().captured < 0, "side contact misses drill");
    owner.position = {};
    target.position = {0, 0, -150};
    expect(contact() && combat.specials.front().captured == 1, "front face captures target");
    advance(2);
    expect(target.vitals.health == 4081 && owner.parts.drillSpeed == 478 &&
               owner.parts.drillAngle == 478 && target.drillPose && target.drillPose->held,
           "drill slows and rotates target");
    target.position.z = -1025;
    advance(2);
    expect(combat.specials.front().captured < 0 && target.vitals.health == 4081 &&
               owner.parts.drillSpeed == 682,
           "drill release at distance");
    advance(116);
    expect(combat.specials.empty(), "drill ends after 60 ticks");
    advance(2);
    expect(owner.parts.drillSpeed == 674 && owner.parts.drillVoice == drill &&
               combat.sounds.front().pitch == 2048,
           "drill pitch precedes spin down");
    for (int i = 0; i < 172; ++i) {
        advance(1);
        if (!owner.parts.drillVoice) {
            expect(combat.sounds.at(0).voice == drill && !combat.sounds.front().pitch,
                   "spin down releases the active sound");
            break;
        }
    }
    expect(!owner.parts.drillVoice, "drill loop stopped");
    advance(2);
    expect(!owner.parts.drillSpeed && !target.drillPose, "drill stops and target settles");
    for (bool rear : {false, true}) {
        start("HAMMER", rear);
        float sign = rear ? 1.f : -1.f;
        expect(owner.velocity.z * sign > 0, "lunge direction");
        owner.frameOrigin = owner.position - vec3(0, 0, sign * 10);
        target.position.z = sign * 300;
        advance(2);
        expect(!contact() && target.vitals.health == 4096, "nearby car outside lunge");
        target.position.z = sign * 160;
        target.frameOrigin = target.position - vec3(0, 0, sign * 20);
        expect(contact() && target.vitals.health == 4096, "faster target escapes lunge");
        owner.position = {};
        target.position.z = sign * 160;
        target.frameOrigin = target.position;
        expect(contact() && target.vitals.health == 3496, "closing lunge hits once");
        owner.position = {};
        target.position.z = sign * 160;
        expect(contact() && target.vitals.health == 3496, "same target protected");
        Controls press;
        press.secondary = true;
        owner.inventory.selected = Fire;
        owner.inventory.cooldown() = 0;
        combat.fire(s, cars, 0, {});
        combat.fire(s, cars, 0, press);
        expect(combat.shots.empty(), "lunge blocks normal firing");
        advance(118);
        expect(combat.specials.empty(), "lunge ends after 60 ticks");
    }
    auto volley = [&](const char* name, std::initializer_list<int> variants) {
        start(name);
        expect(combat.shots.size() == variants.size(), "volley size");
        size_t i = 0;
        for (int v : variants)
            expect(combat.shots.at(i++).variant == v, "volley variant");
    };
    volley("MINION", {3, 19, 20, 20});
    expect(combat.shots[2].position.x < 0 && combat.shots[3].position.x > 0, "Minion side launchers");
    for (bool rear : {false, true}) {
        start("MINION", rear, {0, .8f, .6f});
        auto& freeze = combat.shots.at(0);
        auto center = combat.shots.at(1).position;
        expect(freeze.position == center + vec3(0, 161, 121) &&
                   freeze.trail.points.front().top == freeze.position &&
                   combat.sounds.at(1).position == freeze.position &&
                   (freeze.frame.forward.z < 0) == rear,
               "Minion raised Freeze launch follows the slope in either direction");
        start("PRIMEVAL", rear, {0, .8f, .6f});
        expect(combat.shots.at(0).position == center, "Primeval uses the regular center mount");
        start("DARKSIDE", rear, {0, .8f, .6f});
        expect(combat.shots.at(0).position == center, "Darkside Freeze uses the regular center mount");
    }
    volley("PRIMEVAL", {22, 22, 23});
    volley("WARTHOG", {14, 14, 14});
    expect(combat.shots[1].color == vec3(1, 0, 0) && combat.shots[2].color == vec3(0, 0, 1),
           "Warthog colors");
    volley("FPOWER", {21});
    advance(14);
    expect(target.vitals.health == 3756, "Flower Power hit");
    volley("GRIMM", {18});
    advance(12);
    expect(target.vitals.health == 3096, "Grimm hit");
    volley("RDKILL", {17});
    expect(combat.sounds.front().pitch == 1000, "Roadkill special pitch");
    target.position.z = -235;
    advance(4);
    expect(target.vitals.health == 3396 && combat.specials.at(0).kind == Effect::Blast,
           "Roadkill hit and blast");
    start("AXEL");
    owner.position.x = 500;
    advance(14);
    expect(combat.specials.at(0).position == vec3(0, 20, 0) && combat.specials.at(0).radius == 650 &&
               target.vitals.health == 4096,
           "Axel ring retains its launch point and slows expansion");
    advance(2);
    expect(target.vitals.health < 4096 && target.velocity.y > 0 && owner.vitals.health == 4096,
           "Axel expanding ring");
    auto hp = target.vitals.health;
    advance(14);
    expect(combat.specials.at(0).radius == 1050, "Axel final visible tick");
    advance(2);
    expect(target.vitals.health == hp && combat.specials.empty(), "Axel hits once");
    combat = {};
    owner = Driver{};
    owner.velocity = {400, 0, -900};
    Controls request;
    request.secondary = true;
    combat.fire(s, cars, 0, request);
    owner.velocity = {};
    advance(2);
    expect(combat.specials.at(0).position == vec3(0, 20, -29), "Axel projects forward speed at launch");
    start("CLUBKID");
    advance(2);
    expect(target.velocity.z > 0 && target.velocity.x != 0, "Club Kid pulls and spins");
    expect(combat.vortices.at(0).scale == .125f && combat.vortices.at(0).angle == 14 &&
               combat.sounds.front().pitch == 1240,
           "vortex first console step");
    advance(358);
    expect(combat.vortices.at(0).scale == 5.71875f && combat.sounds.at(0).pitch == 8400 &&
               owner.velocity == vec3{} && target.vitals.health == 4096,
           "vortex accelerates without direct damage");
    advance(2);
    expect(combat.vortices.empty() && combat.specials.at(0).kind == Effect::Blast &&
               combat.triangles.size() == 12 && !combat.sounds.front().pitch,
           "vortex becomes ring and triangles");
    advance(4);
    expect(target.vitals.health < 4096 && owner.vitals.health < 4096,
           "vortex closing ring includes its owner");
    advance(400);
    expect(combat.triangles.empty() && combat.specials.empty(), "vortex cleanup");
    for (auto name : {"FIRE", "DARKSIDE"}) {
        start(name);
        advance(32);
        expect(target.vitals.health < 4096 && target.burnTicks, "stream ignites opponent");
        expect(bool(target.frozen) == (s.models[0].name == "DARKSIDE"), "combined freeze and flame");
    }
    start("THUMPER");
    advance(18);
    expect(target.vitals.health < 4096 && target.velocity.z < 0, "Thumper waves hit and push");
    start("OUTLAW");
    advance(2);
    expect(target.vitals.health == 4086 && combat.arcs.at(0).links.at(0).target == 1,
           "Outlaw arc connects");
    s.collision.push_back(
        {{0, 0, 1}, {{{-500, 0, -320}, {500, 0, -320}, {500, 500, -320}, {-500, 500, -320}}}, 4});
    advance(2);
    expect(target.vitals.health == 4076 && combat.arcs.at(0).links.at(0).target == 1,
           "Outlaw arc keeps its target through a wall");
    volley("SPECTRE", {15});
    advance(12);
    expect(target.vitals.health == 3696, "Spectre passes wall");
    s.effects[5].resize(8);
    volley("SWEET", {16});
    advance(2);
    const auto& trail = combat.particles.at(0);
    expect(trail.position == combat.shots.at(0).position + vec3(0, 64, 0) && trail.sequence == 5 &&
               trail.duration == 32 && trail.step.y == 1,
           "Sweet Tooth trail rises from a bottom anchor at two ticks per frame");
    s.effects[5].clear();
    s.effects[0].resize(8);
    volley("SWEET", {16});
    advance(3);
    combat.fire(s, cars, 0, {});
    combat.fire(s, cars, 0, request);
    advance(1);
    expect(combat.specials.at(0).position == vec3(0, 60, -183) &&
               combat.particles.at(0).position.z == -266 && combat.particles.front().size == 256 &&
               combat.triangles.at(0).position == vec3(0, 260, -183),
           "manual head burst at endpoint, ring and debris at last complete midpoint");
    volley("SWEET", {16});
    advance(8);
    expect(combat.shots.at(0).position == vec3(0, 60, -764) &&
               combat.shots.front().pendingVehicle == 1 && target.vitals.health == 4096,
           "head records contact at the end of the step beyond the wall");
    advance(2);
    expect(combat.particles.at(0).position == vec3(0, 60, -764) &&
               combat.specials.at(0).position == vec3(0, 60, -847) && target.vitals.health == 4096 &&
               target.velocity.z < 0,
           "head impact pushes without direct damage and advances before ring creation");
    expect(!combat.active(0, Special) && combat.specials.size() == 1 &&
               owner.inventory.ammo[Special] == 1,
           "Sweet Tooth contact burst beyond wall");
    expect(owner.parts.selection() == 5, "alternate CAR part after three ticks");
    advance(2);
    expect(owner.parts.selection() == 4, "restore first CAR part");
    expect(target.vitals.health < 4096, "Sweet Tooth damage comes from the expanding ring");
    volley("SWEET", {16});
    target.position.x = 2000;
    advance(121);
    expect(combat.active(0, Special), "head remains active through the last half step");
    advance(1);
    expect(!combat.active(0, Special) && combat.specials.at(0).position.z == -10143 &&
               combat.particles.at(0).position.z == -10226,
           "head expires at tick 61 with distinct ring and impact positions");
}
