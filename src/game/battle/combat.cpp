#include "game/battle/combat.hpp"
#include "game/battle/projectiles.hpp"
#include <algorithm>
#include <cmath>
#include <limits>
namespace tm3 {
namespace {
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
    if (!(tick & 1)) {
        std::erase_if(triangles, [](TriangleParticle& p) {
            if (p.position.y < p.floor)
                return true;
            p.velocity.y -= 0x760;
            p.position += vec3((p.velocity + glm::ivec3(512)) >> 10);
            p.angle = (p.angle + p.spin) & 4095;
            return false;
        });
    }
    std::erase_if(fading, [](Shot& shot) {
        if (!(++shot.age & 1))
            shot.trail.sample(shot.position, shot.heading, shot.age / 2);
        return shot.age >= shot.duration;
    });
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
    bool cooling = inventory.cooldown() > 0 && !active(index, inventory.selected);
    if (cooling)
        --inventory.cooldown();
    if (d.gunDelay > 0)
        --d.gunDelay;
    if (d.frozen)
        return;
    auto right = glm::normalize(glm::cross(d.forward(), d.up));
    auto heading = glm::cross(d.up, right);
    int target = index ? input.target : selectTarget(drivers, index, input.lookBack);
    if (!input.primary)
        d.gunDelay = 0;
    else if (!d.gunDelay) {
        auto p = mountPosition(model, d, d.rightSide ? Mount::Right : Mount::Left);
        float speed = std::max(1.f, 6144 + glm::dot(d.velocity, heading));
        shots.push_back({p, heading * speed, {1, 1, 0}, int(index), -1, -1, 0, 360, 10, 0, 0, -1});
        sounds.push_back({8, 0x6f4, p});
        d.rightSide = !d.rightSide;
        d.gunDelay = 8;
    }
    if (press && std::any_of(specials.begin(), specials.end(), [&](const SpecialEffect& e) {
            return e.owner == int(index) && (e.kind == Effect::Drill || e.kind == Effect::Lunge);
        }))
        return;
    auto slot = inventory.selected;
    // CPU rear actions follow the special command path, bypassing the timer.
    if (!press || (!index && !inventory.ammo[slot]) || (cooling && !(index && input.lookBack)))
        return;
    fireSelected(s, drivers, index, input.lookBack, target);
}

void Combat::freeze(const Scene& s, std::span<Driver> drivers, size_t index) {
    auto& d = drivers[index];
    launch(*this, s, d, Freeze, 3, selectTarget(drivers, index, false), false);
    contactImpulse(s.models[d.model], d, d.pendingImpulse);
    d.pendingImpulse = {};
}

void Combat::fireSelected(const Scene& s, std::span<Driver> drivers, size_t index, bool rear,
                          int target) {
    auto& d = drivers[index];
    auto& inventory = d.inventory;
    auto& model = s.models[d.model];
    auto slot = inventory.selected;
    if (active(index, slot)) {
        if (slot == Special && model.name == "SWEET")
            sounds.push_back({carSoundBase + int(d.model), 0x4b0, d.position});
        if (slot == Eye)
            for (auto& shot : shots)
                if (shot.owner == int(index) && shot.slot == Eye)
                    launchBeam(*this, s, index, &shot.position);
        inventory.cooldown() = 60;
        for (auto& shot : shots)
            if (shot.owner == int(index) && shot.slot == slot && shot.detonable())
                shot.duration = shot.age;
        return;
    }
    constexpr int variants[]{0, 1, 2, 3, 4, -1, 5, 6, 7, 8};
    if (slot <= Mortar && slot != Remote) {
        launch(*this, s, d, slot, variants[slot], target, rear);
    } else if (slot == Radar) {
        launchBeam(*this, s, index, nullptr);
    } else if (slot == Remote || slot == Eye) {
        auto heading = glm::cross(d.up, glm::normalize(glm::cross(d.forward(), d.up)));
        auto source = center(s, d) - heading * model.vehicle.halfLength;
        auto ground = trace(s, source, source - vertical * 16384.f, Trace::Road);
        if (ground.found)
            source.y -= 16384 * ground.fraction;
        shots.push_back(
            {source, {}, {}, int(index), -1, slot, 0, std::numeric_limits<int>::max(), 0, 0, 0, -2});
        sounds.push_back({20, 0x366, source});
    } else if (slot == Ship || slot == Lightning || (slot == Special && model.name == "OUTLAW")) {
        startArc(*this, s, d, slot);
    } else if (slot == Special && model.name == "CLUBKID") {
        startVortex(*this, s, d);
    } else if (slot == Special) {
        beginSpecial(*this, model, d, index, rear);
        launchSpecial(*this, s, d, target, rear);
    } else
        return;
    contactImpulse(model, d, d.pendingImpulse);
    d.pendingImpulse = {};
    inventory.cooldown() = slot == Speed ? 12 : slot == Special && model.name == "OUTLAW" ? 240 : 60;
    if (!index && !active(index, slot) && --inventory.ammo[slot] == 0)
        inventory.cycle(1);
}

void Combat::damageObject(Scene& scene, int entry, int damage, vec3 point) {
    if (entry < 0)
        return;
    auto& obj = scene.objects.at(entry);
    if (obj.destroyed())
        return;
    auto& frame = obj.current();
    obj.damage += damage;
    if (obj.damage < frame.threshold)
        return;
    // applyMapEntryDamage advances one frame per hit and carries the total.
    ++obj.state;
    if (obj.destroyed())
        destroyed.push_back(entry);
    bursts.push_back({point, 250});
    sounds.push_back({21, 1100, point});
    if (!frame.fragments)
        return;
    for (size_t i = frame.range.first; i < frame.range.first + frame.range.count; i += 3) {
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
    advanceArcs(*this, s, drivers);
    advanceBeams(*this, s, drivers);
    updateVortices(*this, s, drivers);
    if (!(tick & 1))
        updateStreams(*this, s, drivers);
    for (auto& shot : shots) {
        auto& p = shot.position;
        auto& v = shot.velocity;
        if (shot.age >= shot.duration)
            continue;
        if (shot.variant == -5) {
            updateDrop(s, shot);
            continue;
        }
        if (shot.slot == Remote || shot.slot == Eye) {
            if (!drivers[shot.owner].vitals.alive())
                shot.age = shot.duration;
            else {
                ++shot.age;
                if (shot.slot == Eye)
                    continue;
                for (auto& other : drivers)
                    if (int(other.model) != shot.owner && other.vitals.alive() &&
                        other.touches(s, p, 28))
                        shot.age = shot.duration;
            }
            continue;
        }
        vec3 motion = flightStep(v);
        auto hit = (shot.variant == 15 || shot.variant == 16) ? Hit{} : trace(s, p, p + motion);
        float fraction = hit.fraction;
        int victim = -1;
        for (size_t j = 0; j < drivers.size(); j++) {
            if ((int(j) == shot.owner && (shot.slot != Ricochet || shot.age < 32)) ||
                !drivers[j].vitals.alive())
                continue;
            auto origin = shot.slot == Ricochet ? p + vertical * 64.f : p;
            float time = intercept(s, drivers[j], origin, motion, shot.slot == Ricochet ? 80 : 0);
            if (time < fraction) {
                fraction = time;
                victim = j;
            }
        }
        p += motion * fraction;
        ++shot.age;
        if (victim < 0 && shot.slot == Ricochet && hit.found && hit.surface != 7) {
            float speed = std::min(shot.speed, std::max(1024.f, glm::length(v)));
            v = glm::reflect(glm::normalize(v), hit.normal) * speed;
            p += hit.normal;
            steer(s, shot, drivers);
            continue;
        }
        if (victim < 0 && !hit.found) {
            steer(s, shot, drivers);
            if (glm::any(glm::greaterThan(glm::abs(p), vec3(32767))))
                shot.age = shot.duration;
            if (shot.age < shot.duration)
                continue;
        }
        if (victim < 0 && hit.found)
            damageObject(s, hit.entry, shot.slot < 0 ? 20 : shot.damage, p);
        impact(s, shot, victim >= 0 ? &drivers[victim] : nullptr, hit);
        shot.age = shot.duration;
    }
    detonate(s, drivers);
}
} // namespace tm3
