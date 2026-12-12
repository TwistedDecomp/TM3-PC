#include "game/battle/combat.hpp"
#include "game/battle/flight.hpp"
#include <algorithm>
#include <cmath>
namespace tm3 {
namespace {
struct Tuning {
    int speed, damage, turn, impulse, sample, pitch;
    vec3 color;
};
// Rev 1 projectile variants used by the Hollywood roster and pickups.
// Motion is in world units per second, turn is Q12 per 30 Hz frame.
constexpr Tuning stats[] = {
    {6000, 300, 800, 1200, 15, 1880, {1, 1, .12f}},   {6000, 400, 2000, 1090, 15, 1560, {.75f, 0, .75f}},
    {6000, 800, 0, 1780, 15, 1180, {0, .25f, 1}},     {4600, 200, 1000, 400, 7, 1180, {.3f, .8f, 1}},
    {5466, 600, 100, 512, 13, 2000, {1, .5f, .1f}},   {5000, 400, 0, 0, 15, 1180, {1, .7f, .3f}},
    {10000, 80, 140, 400, 15, 1880, {.9f, .4f, .3f}}, {6000, 200, 0, 1024, 15, 880, {.4f, 1, .5f}},
    {4363, 500, 800, 1240, 15, 1180, {.6f, .6f, 1}},
};
constexpr Tuning gun{6144, 10, 0, 0, 8, 0x6f4, {1, .95f, .45f}};
constexpr Tuning patriot{5000, 130, 1600, 1300, 15, 1200, {1, 1, 1}};
constexpr vec3 vertical{0, 1, 0};
vec3 center(const Scene& s, const Driver& d) {
    return d.position + d.up * (s.models[d.model].extent.y * .5f);
}
// Sweep a point through the victim's oriented model bounds.
float intercept(const Scene& s, const Driver& d, vec3 start, vec3 motion, float extra) {
    auto right = glm::normalize(glm::cross(d.forward(), d.up));
    auto inverse = glm::transpose(glm::mat3(right, d.up, glm::cross(right, d.up)));
    vec3 local = inverse * (start - center(s, d));
    vec3 step = inverse * motion;
    auto half = s.models[d.model].extent;
    half.y *= .5f;
    half += extra;
    float lo = 0, hi = 1;
    for (int k = 0; k < 3; k++) {
        if (std::abs(step[k]) < 1e-5f) {
            if (std::abs(local[k]) > half[k])
                return 2;
            continue;
        }
        float a = (-half[k] - local[k]) / step[k], b = (half[k] - local[k]) / step[k];
        lo = std::max(lo, std::min(a, b));
        hi = std::min(hi, std::max(a, b));
        if (lo > hi)
            return 2;
    }
    return lo;
}
} // namespace
int selectTarget(std::span<const Driver> drivers, size_t owner, bool rear) {
    float best = -1e9f;
    int selected = -1;
    auto axis = drivers[owner].forward() * (rear ? -1.f : 1.f);
    for (size_t i = 0; i < drivers.size(); ++i) {
        if (i == owner || !drivers[i].vitals.alive())
            continue;
        auto delta = drivers[i].position - drivers[owner].position;
        auto distance = std::max(1.f, glm::length(delta));
        float alignment = glm::dot(axis, delta) / distance;
        float score = alignment >= 0 ? 65536 * alignment - distance
                                     : -1e8f + std::abs(65536 * alignment + distance);
        if (score >= best) {
            best = score;
            selected = i;
        }
    }
    return selected;
}
void Combat::beginFrame() {
    sounds.clear();
    ++tick;
    std::erase_if(particles, [](Particle& part) {
        part.position += part.step;
        return ++part.age >= part.duration;
    });
    destroyed.clear();
    std::erase_if(fragments, [](Fragment& f) { return ++f.age >= 150; });
    std::erase_if(bursts, [](Burst& b) { return ++b.age >= 30; });
}
void Combat::fire(const Scene& s, std::span<Driver> drivers, size_t index, Controls input) {
    auto& d = drivers[index];
    auto& model = s.models[d.model];
    auto& inventory = d.inventory;
    bool press = input.secondary && (index || !d.triggerHeld);
    d.triggerHeld = input.secondary;
    if (!d.vitals.alive())
        return;
    if (inventory.cooldown > 0 && !active(index, inventory.selected))
        --inventory.cooldown;
    if (d.gunDelay > 0)
        --d.gunDelay;
    if (!index && inventory.ammo[Special] < model.specialLimit && ++d.regen >= model.regenSeconds * 60) {
        d.regen = 0;
        if (!inventory.ammo[inventory.selected])
            inventory.selected = Special;
        ++inventory.ammo[Special];
    }
    if (d.frozen)
        return;
    auto right = glm::normalize(glm::cross(d.forward(), d.up));
    auto heading = glm::cross(d.up, right);
    int target = index ? input.target : selectTarget(drivers, index, input.lookBack);
    auto launch = [&](int slot, int variant, Tuning t, float side) {
        vec3 axis = heading;
        if (slot != -1 && input.lookBack)
            axis = -axis;
        vec3 source = center(s, d) + right * side * model.vehicle.halfTrack * .65f;
        if (slot == -1)
            source = mountPosition(model, d, side < 0 ? Mount::Left : Mount::Right);
        if (slot == Rain) {
            source = mountPosition(model, d, Mount::Center);
            axis = glm::normalize(axis + d.up * (1600.f / 4096));
            target = -1;
        }
        float speed = std::max(500.f, t.speed + glm::dot(d.velocity, axis));
        auto motion = axis * speed;
        if (slot == Rain && !input.lookBack)
            contactImpulse(model, d, -axis * 200.f);
        if (slot == Mortar || slot == Napalm || variant == 17) {
            float distance = target < 0 ? 3000.f : glm::distance(source, drivers[target].position);
            motion.y += std::min(1450.f, 944 * distance / speed);
        }
        if (slot == Remote) {
            motion = {};
            source -= heading * model.vehicle.halfLength;
            auto ground = trace(s, source, source - vertical * 256.f, Trace::Road);
            if (ground.found)
                source.y += 28 - 256 * ground.fraction;
        }
        if (variant == 14)
            motion += right * (side * 550);
        int duration = slot == Remote ? 36000 : slot == Napalm ? 240 : slot == Ricochet ? 360 : 120;
        if (slot == Rain)
            duration = 2 * (60 + 1); // finishFlightFrame expires when age exceeds duration.
        shots.push_back({source, motion, t.color, int(index), target, slot, 0, duration, t.damage,
                         t.turn / 4096.f, float(t.impulse), variant});
        if (!side || slot == -1)
            sounds.push_back({t.sample, t.pitch, source});
    };
    if (!input.primary)
        d.gunDelay = 0;
    else if (!d.gunDelay) {
        launch(-1, -1, gun, d.rightSide ? 1 : -1);
        d.rightSide = !d.rightSide;
        d.gunDelay = 8;
    }
    auto slot = inventory.selected;
    if (active(index, slot)) {
        if (press) {
            inventory.cooldown = 60;
            for (auto& shot : shots)
                if (shot.owner == int(index) && shot.slot == slot && shot.detonable())
                    shot.duration = shot.age;
        }
        return;
    }
    if (!press || inventory.cooldown || (!index && !inventory.ammo[slot]))
        return;
    constexpr int variants[]{0, 1, 2, 3, 4, -1, 5, 6, 7, 8};
    if (slot <= Mortar && slot != Remote) {
        int variant = variants[slot];
        launch(slot, variant, stats[variant], 0);
    } else if (slot == Remote) {
        launch(slot, -2, {0, 800, 0, 1000, 15, 1180, {1, .1f, .1f}}, 0);
    } else if (slot == Special) {
        beginSpecial(*this, model, d, index, input.lookBack);
        if (model.name == "DARKSIDE")
            launch(Freeze, 3, stats[3], 0);
        if (model.name == "SWEET")
            launch(slot, 16, {5000, 200, 800, 3222, 15, 1200, {1, .3f, .8f}}, 0);
        if (model.name == "WARTHOG") {
            launch(slot, 14, patriot, 0);
            auto t = patriot;
            t.color = {1, 0, 0};
            launch(slot, 14, t, -1);
            t.color = {.1f, .2f, 1};
            launch(slot, 14, t, 1);
        } else if (model.name == "SPECTRE")
            launch(slot, 15, {5000, 400, 2400, 1000, 15, 1400, {.8f, .8f, 1}}, 0);
        else if (model.name == "GRIMM")
            launch(slot, 18, {5000, 1000, 0, 3700, 15, 1100, {.8f, .2f, .1f}}, 0);
        else if (model.name == "RDKILL")
            launch(slot, 17, {5000, 700, 100, 2048, 15, 1180, {.4f, 1, .1f}}, 0);
        else if (model.name == "FPOWER")
            launch(slot, 21, {4000, 340, 2000, 2048, 15, 1560, {1, .4f, .7f}}, 0);
        else if (model.name == "MINION" || model.name == "PRIMEVAL") {
            bool minion = model.name == "MINION";
            if (minion)
                launch(Freeze, 3, stats[3], 0);
            launch(slot, minion ? 19 : 22, {4096, 600, 1024, 1400, 15, 1200, {1, .5f, 0}}, 0);
            for (int side : {-1, 1})
                launch(slot, minion ? 20 : 23,
                       {5000, minion ? 300 : 340, 2000, 1200, 15, 1400, {1, .5f, .2f}}, side);
        }
    } else
        return;
    inventory.cooldown = slot == Speed ? 12 : slot == Special && model.name == "OUTLAW" ? 240 : 60;
    if (!index && !active(index, slot) && --inventory.ammo[slot] == 0)
        inventory.cycle(1);
}

void Combat::damageObject(Scene& scene, int entry, int damage, vec3 point) {
    if (entry < 0)
        return;
    auto& obj = scene.objects.at(entry);
    if (obj.threshold <= 0 || obj.destroyed())
        return;
    obj.damage += damage;
    if (!obj.destroyed())
        return;
    destroyed.push_back(entry);
    bursts.push_back({point, 250});
    sounds.push_back({21, 1100, point});
    if (!obj.fragments)
        return;
    for (size_t i = obj.range.first; i < obj.range.first + obj.range.count; i += 3) {
        auto& mesh = scene.terrain;
        vec3 middle = (mesh[i].position + mesh[i + 1].position + mesh[i + 2].position) / 3.f;
        vec3 outward = middle - point;
        outward.y = std::abs(outward.y) + 150;
        fragments.push_back({{i, 3}, middle, glm::normalize(outward) * (500.f + float(i % 600))});
    }
}

void Combat::update(Scene& s, std::span<Driver> drivers) {
    updateFire(s, drivers);
    updateSpecials(*this, s, drivers);
    for (auto& shot : shots) {
        auto& p = shot.position;
        auto& v = shot.velocity;
        if (shot.age >= shot.duration)
            continue;
        if (shot.variant == -5) {
            updateDrop(s, shot);
            continue;
        }
        if (shot.slot == Remote) {
            if (!drivers[shot.owner].vitals.alive())
                shot.age = shot.duration;
            else
                ++shot.age;
            continue;
        }
        if (shot.turn && shot.target >= 0 && drivers[shot.target].vitals.alive()) {
            auto delta = center(s, drivers[shot.target]) - p;
            if (glm::length(delta) > 1) {
                auto desired = glm::normalize(delta);
                auto heading = glm::normalize(v);
                auto strength = std::max(0.f, glm::dot(heading, desired));
                v = glm::length(v) * glm::normalize(heading + desired * (shot.turn * strength * .5f));
            }
        }
        if (shot.slot == Mortar || shot.slot == Napalm || shot.variant == 17)
            v.y -= 1888 * Driver::dt;
        vec3 motion = (shot.slot == Rain || shot.slot < 0) ? flightStep(v) : v * Driver::dt;
        auto hit = shot.variant == 15 ? Hit{} : trace(s, p, p + motion);
        float fraction = hit.fraction;
        int victim = -1;
        for (size_t j = 0; j < drivers.size(); j++) {
            if (int(j) == shot.owner || !drivers[j].vitals.alive())
                continue;
            float time = intercept(s, drivers[j], p, motion,
                                   shot.slot == Ricochet ? 80
                                   : shot.variant == -4  ? 100
                                   : shot.variant == -3  ? 40
                                                         : 0);
            if (time < fraction) {
                fraction = time;
                victim = j;
            }
        }
        p += motion * fraction;
        ++shot.age;
        if (victim >= 0) {
            auto& d = drivers[victim];
            int damage = shot.damage;
            if (shot.variant == 14)
                damage += int(std::round(130.f * (shot.age - 1) / shot.duration));
            d.vitals.damage(damage);
            if (shot.slot == Freeze)
                d.frozen = 180;
            if (shot.slot == Napalm || shot.variant == -3)
                d.burning = 120;
            if (shot.slot == Rain)
                contactImpulse(s.models[d.model], d, glm::normalize(v) * shot.impulse);
            else
                d.velocity += glm::normalize(v) * (shot.impulse * .35f);
            if (shot.slot == Ricochet)
                d.velocity.y += 1800;
        } else if (hit.found && shot.slot == Ricochet) {
            v = glm::reflect(v, hit.normal);
            p += hit.normal;
            continue;
        } else if (!hit.found) {
            if (shot.slot == Rain && !(shot.age & 1)) {
                levelRain(shot);
                spawnParticle(s, p, 128, 2, {v.x / 4, 256, v.z / 4});
            }
            continue;
        }
        bool bullet = shot.slot < 0 || shot.variant == -3 || shot.variant == -4;
        if (victim < 0)
            damageObject(s, hit.entry, bullet ? 20 : shot.damage, p);
        if (shot.slot == Rain) {
            shot.age = shot.duration;
            continue; // The impact and the second press both resolve in detonate.
        }
        if (shot.slot < 0) {
            spawnParticle(s, p, 60, 2);
            static constexpr int samples[]{6, -1, 24, 16, -1, -1, 6, 6, 6};
            int sample = samples[victim < 0 ? hit.surface : 0];
            if (sample >= 0)
                sounds.push_back({sample, sample == 6 ? 2800 : 1400, p});
        } else
            bursts.push_back({p, bullet ? 35.f : 150.f});
        if (!bullet)
            sounds.push_back({21, 1800, p});
        shot.age = shot.duration;
    }
    detonate(s, drivers);
}
} // namespace tm3
