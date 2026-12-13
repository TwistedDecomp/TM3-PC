#include "app/check.hpp"
#include "audio/effects.hpp"
#include "game/battle/flight.hpp"
#include "game/battle/match.hpp"
#include "game/camera.hpp"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace tm3 {
namespace {
void checkSound(const Bytes& bank, EngineSound settings) {
    EffectMixer mixer;
    Combat combat;
    for (int sample : {0, 4, 6, 7, 8, 10, 11, 13, 14, 15, 16, 20, 21, 22, 24, 26, 29})
        combat.sounds.push_back({sample, 1200, {100, 0, -1000}});
    mixer.step(bank, combat, Camera{});
    // Run beyond the end of every engine loop at the lowest idle pitch.
    std::array<Stereo, 1024> samples;
    for (int block = 0; block < 144; block++) {
        combat.beginFrame();
        combat.sounds.push_back(engineSound(settings, 1, {}, block < 32 ? 0 : 1200, true));
        if (block == 32)
            combat.sounds.push_back({5, 2000, {}});
        mixer.step(bank, combat, Camera{});
        mixer.mix(samples);
        if (std::any_of(samples.begin(), samples.end(),
                        [](Stereo f) { return !std::isfinite(f.left) || !std::isfinite(f.right); }) ||
            std::all_of(samples.begin(), samples.end(),
                        [](Stereo f) { return f.left == 0 && f.right == 0; }))
            throw std::runtime_error("Invalid or silent engine block");
    }
}

void checkSpecialInventory(const CarModel& car, Inventory inventory, size_t i) {
    // Rev 1 max ammo and Q12 intervals converted to seconds, in PC roster order.
    constexpr int limits[]{5, 3, 5, 5, 4, 5, 3, 4, 5, 5, 5, 5, 5, 5, 4, 5};
    constexpr int seconds[]{60, 45, 60, 50, 45, 30, 60, 35, 30, 45, 60, 45, 45, 60, 60, 60};
    if (car.specialLimit != limits[i] || car.regenSeconds != seconds[i] ||
        inventory.ammo[Special] != 2 || inventory.selected != Special)
        throw std::runtime_error("Invalid special inventory for " + car.name);
    inventory.selected = Fire;
    for (int n = 2; n <= limits[i]; ++n) {
        for (int tick = 0; tick < seconds[i] * 30; ++tick)
            inventory.regenerate(car.regenSeconds, car.specialLimit);
        if (inventory.ammo[Special] != n)
            throw std::runtime_error("Early special recharge for " + car.name);
        inventory.regenerate(car.regenSeconds, car.specialLimit);
        if (inventory.ammo[Special] != std::min(n + 1, limits[i]) || inventory.selected != Fire)
            throw std::runtime_error("Invalid special recharge for " + car.name);
    }
}
void checkBeamPickups(Scene& s) {
    for (auto& item : s.pickupSpawns) {
        if (item.kind != 11 && item.kind != 12)
            continue;
        bool eye = item.kind == 12;
        if ((eye ? s.effectModels[7].empty() : s.radarDish.empty()) || s.effectSprites[5].empty() ||
            s.effectSprites[7].empty())
            throw std::runtime_error("Missing map beam geometry");
        Driver driver;
        driver.reset(s, 0);
        auto& inv = driver.inventory;
        inv.ammo.fill(0);
        if (!inv.collect(item.kind, item.amount) || inv.selected != (eye ? Eye : Radar))
            throw std::runtime_error("Invalid map beam pickup");
        Combat combat;
        auto cars = std::span<Driver>(&driver, 1);
        Controls fire;
        fire.secondary = true;
        combat.fire(s, cars, 0, fire);
        if (eye) {
            if (!combat.active(0, Eye) || inv.ammo[Eye] != item.amount)
                throw std::runtime_error("Eye did not arm");
            combat.fire(s, cars, 0, {});
            combat.fire(s, cars, 0, fire);
        }
        if (combat.beams.size() != 1 || combat.beamTint == vec3(0))
            throw std::runtime_error("Missing beam");
        // Rev 1 solo spawn zero. Radar has no opponent to turn the dish.
        if (s.boundarySurface != 7 || s.missingTiles.count() != (eye ? 3152u : 3115u))
            throw std::runtime_error("Incorrect map boundary for beam");
        int frames = 0;
        while (frames < 96 && !combat.beams.empty()) {
            ++frames;
            combat.beginFrame();
            combat.update(s, cars);
            for (auto& beam : combat.beams)
                if (!std::isfinite(glm::length(beam.end)))
                    throw std::runtime_error("Invalid beam endpoint");
        }
        if (frames != (eye ? 50 : 40) || combat.fires.size() != 1)
            throw std::runtime_error("Incorrect beam impact or exit time");
        if (!combat.beams.empty() || combat.beamTint != vec3(0) ||
            inv.ammo[eye ? Eye : Radar] != item.amount - 1)
            throw std::runtime_error("Map beam did not expire or consume one round");
        for (auto& obj : s.objects)
            obj.reset();
    }
}
void checkArcPickups(Scene& s) {
    for (auto& item : s.pickupSpawns) {
        if (item.kind != 5 && item.kind != 13)
            continue;
        bool ship = item.kind == 13;
        auto count = std::count_if(s.targets.begin(), s.targets.end(),
                                   [&](auto& target) { return target.kind == (ship ? 5 : 3); });
        if (!count || (ship && count != 6) || s.effects[4].empty() || s.effectSprites[3].empty())
            throw std::runtime_error("Missing map arc targets or textures");
        Driver driver;
        driver.reset(s, 0);
        driver.inventory.ammo.fill(0);
        if (!driver.inventory.collect(item.kind, item.amount) ||
            driver.inventory.selected != (ship ? Ship : Lightning))
            throw std::runtime_error("Invalid map pickup");
        Combat combat;
        Controls fire;
        fire.secondary = true;
        std::span<Driver> solo(&driver, 1);
        combat.fire(s, solo, 0, fire);
        if (combat.arcs.size() != size_t(count))
            throw std::runtime_error("Missing map activation");
        for (int i = 0; i < 182; ++i) {
            combat.beginFrame();
            combat.update(s, solo);
            for (auto& node : combat.arcs)
                for (auto& link : node.links)
                    if (!std::isfinite(glm::length(link.end)))
                        throw std::runtime_error("Invalid ribbon endpoint");
        }
        if (!combat.arcs.empty() || combat.arcFlash)
            throw std::runtime_error("Map arc did not expire");
    }
}
void checkResponse(const CarModel& car) {
    // Isolate the CAR geometry and masses on level ground, independent of
    // the driving route. Follow a forward hit, lift and diagonal blast.
    for (vec3 kick : {vec3(0, 0, -1780), vec3(0, 1800, 0), vec3(2323, 1111, 2400)}) {
        Driver d;
        contactImpulse(car, d, kick);
        if (d.response.points[0].velocity == d.response.points[7].velocity)
            throw std::runtime_error("Missing contact mass difference for " + car.name);
        for (int step = 0; step < 240; ++step) {
            d.response.advance(car, {true, true, true, true});
            if (!std::isfinite(glm::length(d.bodyOrigin())) ||
                !std::isfinite(glm::length(d.aimAxis())) || (step < 4 && !d.response.active))
                throw std::runtime_error("Invalid contact motion for " + car.name);
        }
        if (d.response.active || d.bodyOrigin() != d.position || d.aimAxis() != d.forward())
            throw std::runtime_error("Contact motion failed to settle for " + car.name);
    }
}

void checkDriving(const Scene& s) {
    Driver d;
    Camera camera;
    for (size_t j = 0; j < s.spawns.size(); j++) {
        d.reset(s, j);
        for (int view = 0; view < 4; view++) {
            for (bool reverse : {false, true}) {
                camera.update(s, d, reverse);
                if (!std::isfinite(glm::length(camera.eye)) ||
                    !(glm::length(glm::cross(camera.forward, camera.up)) > 0.01f))
                    throw std::runtime_error("Invalid camera at spawn");
            }
            camera.cycle();
        }
    }
    d.reset(s, 0);
    auto start = d.position;
    for (int j = 0; j < 120; j++) {
        d.step(s, {4, 15});
        if (j == 59 && glm::distance(start, d.position) < 1)
            throw std::runtime_error("Car failed to move from spawn");
    }
    if (!std::isfinite(glm::length(d.position)) || !std::isfinite(glm::length(d.up)))
        throw std::runtime_error("Invalid simulation state");

    // Isolate transmission behavior from the first wall in each arena.
    Transmission drive;
    float speed = 0;
    for (int i = 0; i < 720; i++)
        speed += Driver::dt * drive.step(s.models[0].vehicle, {0, 15}, speed);
    if (drive.gear != 5 || !std::isfinite(speed) || speed <= 0)
        throw std::runtime_error("Forward shift check failed");
    for (auto& spawn : s.pickupSpawns) {
        if (spawn.entry >= 0)
            continue;
        if (!s.pickupRanges.at(spawn.kind).count)
            throw std::runtime_error("Missing pickup model");
        Pickups pickups(s);
        d.reset(s, 0);
        d.vitals.health = 1;
        d.position = spawn.position;
        d.transmission.energy = 0;
        if (!pickups.step(s, d) ||
            (spawn.kind == 14 && d.transmission.energy != Transmission::capacity) ||
            (spawn.health() && d.vitals.health == 1))
            throw std::runtime_error("Pickup collection failed");
    }
}
// Fire short machine-gun segments at actual TER faces. A later frame may
// have a different outline, so acquire a fresh damageable face for each hit.
void checkLinkedPickups(Scene& s) {
    for (size_t i = 0; i < s.pickupSpawns.size(); ++i) {
        const auto& spawn = s.pickupSpawns[i];
        int entry = spawn.entry;
        if (entry < 0)
            continue;
        Match match(s);
        auto& obj = s.objects.at(entry);
        auto& item = match.pickups.items().at(i);
        for (int n = 0; n < 32 && !obj.destroyed(); ++n) {
            if (item.remaining != -1 || !obj.current().range.count)
                throw std::runtime_error("Invalid hidden pickup or scenery");
            bool aimed = false;
            for (auto& face : s.collision) {
                if (face.entry != entry || face.frameOwner != entry || face.frame != obj.state)
                    continue;
                vec3 center{};
                for (int j = 0; j < face.count; ++j)
                    center += face.vertices[j] / float(face.count);
                auto muzzle = center + face.normal * 16.f;
                if (trace(s, muzzle, center - face.normal * 16.f).entry != entry)
                    continue;
                match.combat.shots.push_back(
                    {muzzle, -face.normal * 6144.f, {1, 1, 0}, 0, -1, -1, 0, 360, 10, 0, 0, -1});
                aimed = true;
                break;
            }
            if (!aimed)
                throw std::runtime_error("No damageable face for linked pickup");
            auto prior = obj.damage;
            for (int frame = 0; frame < 3; ++frame) {
                match.step(s, {});
                if (obj.damage != prior)
                    throw std::runtime_error("Premature scenery damage");
            }
            match.step(s, {});
            if (obj.damage != prior + 20)
                throw std::runtime_error("Scenery did not receive gun damage");
        }
        if (!obj.destroyed() || item.remaining)
            throw std::runtime_error("Pickup not released after final transition");
        auto& driver = match.drivers.front();
        driver.position = spawn.position;
        driver.inventory.ammo.fill(0);
        driver.transmission.energy = 0;
        driver.vitals.health = 1;
        if (!match.pickups.collect(s, driver) || !item.remaining)
            throw std::runtime_error("Released pickup could not be collected");
        match.restart(s);
        if (obj.state || obj.damage || match.pickups.items().at(i).remaining != -1)
            throw std::runtime_error("Restart failed to restore linked pickup");
    }
}
void checkScenery(Scene& s, Match& match) {
    if (s.objects.size() != 1 || s.portals.size() != 2 || s.billboards.size() != 27 ||
        s.objects[0].current().range.count != 36)
        throw std::runtime_error("Hollywood placement counts changed");
    if (s.grid.cells.size() != 4096 || s.grid.indices.size() != 3044 ||
        s.grid.planes.size() != s.collision.size())
        throw std::runtime_error("Hollywood collision table mismatch");
    // Fire through the authored face from just in front of the sign.
    auto face =
        std::find_if(s.collision.begin(), s.collision.end(), [](auto& f) { return f.entry == 0; });
    if (face == s.collision.end())
        throw std::runtime_error("Missing Hollywood sign");
    vec3 center = (face->vertices[0] + face->vertices[2]) * .5f;
    auto start = center + face->normal * 150.f;
    auto end = center - face->normal * 5.f;
    if (traceMapSegment(s, start, end).entry != 0)
        throw std::runtime_error("Hollywood sign missing from collision grid");
    auto& d = match.drivers[0];
    d.position = start - vec3(0, s.models[0].extent.y * .5f, 0);
    d.yaw = std::atan2(-face->normal.x, face->normal.z);
    Controls controls;
    controls.primary = true;
    for (int i = 0; i < 22; ++i) {
        match.combat.beginFrame();
        match.combat.fire(s, match.drivers, 0, controls);
        match.combat.update(s, match.drivers);
        if (i == 15 && s.objects[0].damage != 40)
            throw std::runtime_error("Sign damage mismatch");
    }
    if (!s.objects[0].destroyed() || match.combat.fragments.empty() || trace(s, start, end).found ||
        traceMapSegment(s, start, end).found)
        throw std::runtime_error("Sign destruction failed");
    match.restart(s);
    if (trace(s, start, end).entry != 0 || traceMapSegment(s, start, end).entry != 0)
        throw std::runtime_error("Sign not restored");
    for (auto& portal : s.portals) {
        auto& driver = match.drivers.front();
        driver.position = portal.origin - vec3(0, 70, 0);
        driver.velocity = {0, 0, 250};
        match.step(s, {});
        if (!match.teleported || match.respawned || driver.position != portal.destination ||
            glm::length(driver.velocity) > 0.01f ||
            glm::dot(driver.forward(), glm::normalize(portal.forward)) < .99f)
            throw std::runtime_error("Teleport failed");
        match.restart(s);
    }
}
void checkRetaliation(Scene& s) {
    // Thumper's first regular decision is frame five. Resolve Power on
    // frame four, so an ordinary acquisition cannot satisfy this check.
    for (int prior : {1000, 1001}) {
        Match match(s);
        auto& player = match.drivers[0];
        auto& target = match.drivers[2];
        match.drivers[1].vitals.health = 0;
        target.position = player.position + player.forward() * 330.f;
        target.yaw = player.yaw + glm::radians(180.f);
        target.takeDamage(prior, 0);
        player.inventory.selected = Power;
        player.inventory.ammo[Power] = 1;
        for (int frame = 0; frame < 4; ++frame)
            match.step(s, {.secondary = frame == 0});
        if (target.vitals.maximum - target.vitals.health != prior + 800 ||
            match.pursuitTarget(2) != (prior == 1000 ? -1 : 0))
            throw std::runtime_error("Hollywood damage response failed");
    }
}
void checkDrill(Disc& disc) {
    // Follow the high-detail CAR pivot in a moving Hollywood capture.
    auto s = loadScene(disc, 0, 1, true);
    Match match(s);
    auto& owner = match.drivers.front();
    auto& other = match.drivers.at(1);
    auto& car = s.models.front();
    auto drill =
        std::find_if(car.parts.begin(), car.parts.end(), [](const Part& p) { return p.kind == 4; });
    if (drill == car.parts.end() || drill->origin != vec3(-2, 40, -125))
        throw std::runtime_error("Missing Auger drill pivot");
    other.position = owner.position + owner.forward() * 286.f;
    other.yaw = owner.yaw + glm::radians(180.f);
    int initial = other.vitals.health;
    int ramDamage = 0;
    auto& victim = s.models[other.model].vehicle;
    int coefficient = roundQ12(car.vehicle.impactDealt * victim.impactReceived);
    for (int i = 0; i < 176; ++i) {
        Controls u;
        u.secondary = i == 0;
        u.throttle = i > 10 && i < 65 ? 15 : 0;
        u.steer = i >= 20 && i < 45 ? 16 : 0;
        match.step(s, u);
        if (i >= 120) {
            for (const auto& sound : match.combat.sounds)
                if (sound.sample == 29 && glm::distance(sound.position, other.bodyOrigin()) < 300.f)
                    ramDamage += 4 * roundQ12(coefficient * (sound.volume / 8));
            if (initial - other.vitals.health != 900 + ramDamage)
                throw std::runtime_error("Incorrect ram damage after Auger release");
        } else if (i & 1) {
            if (initial - other.vitals.health != 15 * ((i + 1) / 2))
                throw std::runtime_error("Incorrect damage during Auger capture");
            auto pivot = owner.bodyOrigin() + owner.bodyBasis() * drill->origin;
            auto offset = other.pivot(s) - pivot;
            if (!other.drillPose || !other.drillPose->held || !std::isfinite(glm::length(offset)) ||
                glm::length(glm::vec2(offset.x, offset.z)) > 4 || other.fallen)
                throw std::runtime_error("Auger lost its target on a turn");
        }
    }
    if (!ramDamage)
        throw std::runtime_error("Missing ram after Auger release");
    if (other.drillPose)
        throw std::runtime_error("Auger release failed");
    // A second impact can carry the released car over a curb. Require
    // sustained support within two seconds of release, across several steps.
    int supported = 0;
    for (int i = 176; i < 240 && supported < 6; ++i) {
        match.step(s, {});
        if (other.fallen || !other.vitals.alive() || other.drillPose)
            throw std::runtime_error("Auger target failed to recover");
        supported = other.suspension.grounded >= 3 ? supported + 1 : 0;
    }
    if (supported < 6)
        throw std::runtime_error("Auger target failed to land");
}

void checkHollywood(Scene& s) {
    Match match(s);
    const auto& regions = s.navigation.regions;
    if (s.navigation.nodes.size() != 72 || regions.size() != 2 || regions[0].slots.size() != 77 ||
        regions[1].slots.size() != 30 || match.opponents() != 2)
        throw std::runtime_error("Incomplete Hollywood roster or graph");
    if (s.models[0].mounts[2] != vec3(4, 75, -140) || s.effects[3].empty() || !s.effectSizes[0].x ||
        !s.effectSizes[6].x || s.effectSprites[2].size() != 3 || s.effectSprites[4].empty() ||
        s.effectModels[2].empty())
        throw std::runtime_error("Missing Hollywood shot assets");
    checkRetaliation(s);
    checkScenery(s, match);
    std::array<bool, 3> arrived{};
    bool tookDamage = false, chasedCPU = false;
    std::array<bool, 3> pursued{};
    // One driver can regain the pursuit slot after a respawn. Observe
    // through a second life if necessary, including every intervening frame.
    for (int i = 0; i < 60 * 180 && match.outcome == Outcome::Playing; ++i) {
        match.step(s, {});
        int pursuers = 0;
        for (size_t j = 1; j < match.drivers.size(); ++j) {
            int target = match.pursuitTarget(j);
            chasedCPU |= target > 0;
            pursued[j] |= target == 0;
            pursuers += target == 0;
        }
        if (s.navigation.pursuerLimit != 1 || pursuers > 1)
            throw std::runtime_error("Hollywood pursuer limit");
        const auto& vitals = match.drivers.front().vitals;
        tookDamage |= vitals.health < vitals.maximum;
        for (auto& d : match.drivers)
            if (glm::distance(d.position, match.drivers[0].position) < 1200)
                arrived[d.model] = true;
        if (i >= 60 * 90 && pursued[1] && pursued[2] && chasedCPU && arrived[1] && arrived[2] &&
            tookDamage)
            break;
    }
    if (!arrived[1] || !arrived[2] || !tookDamage)
        throw std::runtime_error("Hollywood approach or player damage failed");
    if (!pursued[1] || !pursued[2] || !chasedCPU)
        throw std::runtime_error("Hollywood pursuit handoff failed");
    for (size_t i = 0; i < s.spawns.size(); ++i) {
        Driver car;
        car.reset(s, i);
        if (car.suspension.grounded < 3)
            throw std::runtime_error("Hollywood spawn lacks wheel support");
        for (int frame = 0; frame < 600; ++frame) {
            Controls input;
            input.throttle = 15;
            input.jump = frame == 90;
            input.steer = (frame / 90) % 2 ? 10 : 0;
            car.step(s, input);
            if (car.fallen || !std::isfinite(glm::length(car.position)) ||
                !std::isfinite(glm::length(car.velocity)))
                throw std::runtime_error("Invalid Hollywood drive");
        }
    }
}
} // namespace
void check(Disc& disc) {
    if (disc.rumble.front().hold != 1 || disc.rumble[17].duration != 120 ||
        disc.rumble[17].priority != 0 || disc.rumble.back().initial != 255 ||
        std::any_of(disc.rumble.begin(), disc.rumble.end(),
                    [](auto p) { return (!p.hold && !p.duration) || p.priority > 4; }))
        throw std::runtime_error("Invalid controller preset table");
    checkDrill(disc);
    Bytes bank;
    if (disc.contains("TM3.VAB"))
        bank = disc.read("TM3.VAB");
    else
        std::cout << "No TM3.VAB, skipping effects check\n";
    if (!bank.empty() && !decodeSample(bank, 4).loop)
        throw std::runtime_error("Missing vortex loop");
    for (size_t i = 0; i < cars.size(); i++) {
        auto s = loadScene(disc, i % worlds.size(), i, i == 0);
        if (!bank.empty()) {
            checkSound(bank, s.models[0].vehicle.sound);
            if (s.models[0].specialSound.pcm.empty())
                throw std::runtime_error("Missing car sound");
        }
        Driver driver;
        driver.reset(s, 0);
        checkSpecialInventory(s.models.front(), driver.inventory, i);
        if (s.models.front().vehicle.damageTargetThreshold !=
            (s.models.front().name == "PRIMEVAL" ? 1000 : 1800))
            throw std::runtime_error("Invalid damage target threshold for " + s.models.front().name);
        Combat combat;
        Controls fire;
        fire.secondary = true;
        std::span<Driver> solo(&driver, 1);
        combat.fire(s, solo, 0, fire);
        constexpr uint8_t expected[]{35, 22, 23, 24, 25, 26, 27, 28, 29, 30, 37, 31, 32, 33, 34, 36};
        if (driver.rumbleRequests.empty() || driver.rumbleRequests.back() != expected[i])
            throw std::runtime_error("Incorrect special rumble for " + s.models.front().name);
        if ((combat.shots.empty() && combat.specials.empty() && combat.emitters.empty() &&
             combat.arcs.empty() && combat.vortices.empty()) ||
            combat.sounds.empty())
            throw std::runtime_error("Missing special attack");
        for (int tick = 0; tick < 180; ++tick) {
            combat.beginFrame();
            combat.beforeVehicles(s, solo);
            combat.update(s, solo);
            for (auto& shot : combat.shots)
                if (!std::isfinite(glm::length(shot.position)))
                    throw std::runtime_error("Invalid special effect");
        }
        checkBeamPickups(s);
        checkArcPickups(s);
        checkResponse(s.models.front());
        checkDriving(s);
        if (i < worlds.size())
            checkLinkedPickups(s);
        if (i == 0)
            checkHollywood(s);
        std::cout << worlds[i % worlds.size()] << " " << s.terrain.size() / 3 << " terrain triangles, "
                  << s.spawns.size() << " spawns, " << s.pickupSpawns.size() << " pickups, " << cars[i]
                  << " " << s.models[0].car.size() / 3 << " car triangles\n";
    }
}
} // namespace tm3
