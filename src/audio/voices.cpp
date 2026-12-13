#include "audio/effects.hpp"
#include "game/battle/combat.hpp"
#include "game/battle/contact.hpp"
#include "game/battle/fixed.hpp"
#include "game/battle/match.hpp"
#include <algorithm>
#include <stdexcept>

namespace tm3 {
SoundEvent engineSound(EngineSound sound, unsigned id, glm::vec3 position, int shiftInput, bool alive) {
    // vehicle_frame.c updates pitch and gain from the driven wheels.
    auto scale = [&](int base, int factor) { return base + ((shiftInput * factor + 2048) >> 12); };
    int pitch = alive ? std::clamp(scale(sound.pitch, sound.pitchScale), 1, 16383) : 0;
    return {sound.sample,     pitch, position, id, scale(sound.volume, sound.volumeScale),
            SoundKind::Engine};
}

void EffectMixer::reset() {
    voices.clear();
    eyes = {};
}

void EffectMixer::step(const Bytes& bank, const Scene& scene, const Match& match, const Camera& camera) {
    if (match.outcome == Outcome::Playing)
        for (auto& driver : match.drivers) {
            auto settings = scene.models[driver.model].vehicle.sound;
            trigger(bank,
                    engineSound(settings, unsigned(driver.model + 1), driver.pivot(scene),
                                driver.transmission.shiftInput, driver.vitals.alive()),
                    match.combat.tick);
        }
    step(bank, match.combat, camera);
    if (match.outcome != Outcome::Playing)
        stopTracked();
}

void EffectMixer::stopTracked() {
    std::erase_if(voices,
                  [](const Voice& v) { return v.loops() || v.event.kind == SoundKind::Projectile; });
}

void EffectMixer::trigger(const Bytes& bank, SoundEvent event, unsigned tick) {
    if (event.voice) {
        auto existing = std::find_if(voices.begin(), voices.end(), [&](const Voice& v) {
            return v.event.kind == event.kind && v.event.voice == event.voice;
        });
        if (existing != voices.end()) {
            // vehicle_frame.c replaces a car's previous gun sample at each muzzle flash.
            if (event.pitch && event.kind != SoundKind::Gun) {
                existing->event = event;
                return;
            }
            voices.erase(existing);
        }
    }
    if (!event.pitch)
        return;
    if (!clips.contains(event.sample))
        clips.emplace(event.sample, decodeSample(bank, event.sample));
    if (event.pitch == SoundEvent::defaultPitch)
        event.pitch = clips.at(event.sample).pitch;
    if (event.kind == SoundKind::Engine && !clips.at(event.sample).loop)
        throw std::runtime_error("Missing engine loop");
    if (event.kind == SoundKind::Burst)
        event.pitch += int(tick % 256) - 128;
    auto origin = consoleVector(event.position);
    voices.push_back({event, {origin, origin}});
}

void EffectMixer::step(const Bytes& bank, const Combat& combat, const Camera& camera) {
    for (const auto& event : combat.sounds)
        trigger(bank, event, combat.tick);

    // A tracked launch sound belongs to the projectile, including the period
    // when the entity stays around to draw the trailing ribbon.
    auto follow = [](SoundEvent& event, const std::vector<Shot>& shots) {
        for (const auto& shot : shots)
            if (shot.voice == event.voice) {
                event.position = shot.contactCenter;
                return true;
            }
        return false;
    };
    std::erase_if(voices, [&](Voice& v) {
        return v.event.kind == SoundKind::Projectile && !follow(v.event, combat.shots) &&
               !follow(v.event, combat.fading);
    });

    // Compare the same half of consecutive simulation ticks. Sampling at
    // 60 Hz otherwise halves the radial speeds in calculateDopplerPitch.
    Listener listener(camera);
    auto index = combat.tick % 2;
    auto movement = listener.eye - eyes[index].value_or(listener.eye);
    eyes[index] = listener.eye;
    for (auto& v : voices) {
        const auto& event = v.event;
        if (event.kind == SoundKind::Global) {
            v.gain = {.5f, .5f};
            v.step = event.pitch / 4096.f;
            continue;
        }
        auto position = consoleVector(event.position);
        auto delta = position - listener.eye;
        v.distance = distance3D(vec3(delta));
        v.gain = listener.gains(delta, v.distance, event.volume);
        int pitch = dopplerPitch(event.pitch, delta, position - v.previous[index], movement);
        v.step = std::clamp(pitch, 1, 16383) / 4096.f;
        v.previous[index] = position;
    }
    // sound_voices_update.c gives the nearest 24 sources priority.
    if (voices.size() > 24)
        std::stable_sort(voices.begin(), voices.end(),
                         [](const Voice& a, const Voice& b) { return a.distance < b.distance; });
}
} // namespace tm3
