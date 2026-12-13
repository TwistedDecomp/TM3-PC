#include "audio/effects.hpp"
#include "game/battle/combat.hpp"
#include "game/camera.hpp"
#include "test.hpp"
#include <array>
#include <cmath>
using namespace tm3;

void testSound() {
    // Synthetic VAB with six 16-byte blocks. Each starts with +1,-1
    // signed nibbles at full scale. Only the engine loops.
    constexpr size_t table = 32 + 128 * 16 + 512, start = table + 512;
    Bytes bank(start + 6 * 16);
    bank[0] = 'p';
    bank[1] = 'B';
    bank[2] = 'A';
    bank[3] = 'V';
    bank[18] = 1;
    bank[22] = 6;
    for (int i = 0; i < 6; i++) {
        bank[table + 2 * i + 2] = 2;
        bank[start + i * 16 + 1] = i == 1 ? 7 : 1;
        bank[start + i * 16 + 2] = 0xf1;
    }
    // The VAB loader addresses the first tone of program i for sample i.
    bank[32 + 128 * 16 + 4] = 48;
    expect(decodeSample(bank, 0).pitch == 0x3d5, "low VAB default pitch");
    bank[32 + 128 * 16 + 4] = 60;
    expect(decodeSample(bank, 0).pitch == 0x7aa && decodeSample(bank, 1).pitch == 0x51c,
           "VAB center notes and fallback pitch");
    auto sample = decodeSample(bank, 1);
    expect(sample.loop == 0 && sample.pcm.size() == 28, "loop flag");
    expect(sample.pcm[0] == 4096 && sample.pcm[1] == -4096 && sample.pcm[2] == 0, "ADPCM nibble order");
    bank[start] = 0x10;
    expect(decodeSample(bank, 0).pcm[1] == -256, "ADPCM predictor history");
    EffectMixer mixer;
    std::array<Stereo, 56> output;
    Camera camera;
    Combat combat;
    auto emit = [&](SoundEvent sound) {
        combat.beginFrame();
        combat.sounds.push_back(sound);
        mixer.step(bank, combat, camera);
    };
    EngineSound engine{1, 4096, 4096, 128, 0};
    emit(engineSound(engine, 1, {}, 0, true));
    mixer.mix(output);
    float idle = output[0].left;
    expect(idle == .125f * 3071 / 16384 && output[28].right == idle, "seamless engine loop");
    emit({5, 2000, {}});
    mixer.mix(output);
    expect(output[0].left == idle + .125f * 6143 / 16384 && output[0].right == output[0].left,
           "pickup mix");
    emit(engineSound(engine, 1, {}, 0, false));
    emit({1, 4096, {}, 0, 256, SoundKind::Global});
    mixer.mix(output);
    expect(output[0].left == .0625f && output[28].left == 0, "one-shot sound over silent engine");
    mixer.install(0, sample);
    emit({carSoundBase, 4096, {}, 0, 256, SoundKind::Global});
    mixer.mix(output);
    expect(output[0].right == .0625f && output[28].right == 0, "special ends even with a loop marker");
    emit({carSoundBase, 4096, {}});
    mixer.reset();
    mixer.mix(output);
    expect(output[0].left == 0, "restart drops old voices");

    constexpr float center = .125f * 6143 / 16384;
    emit({1, SoundEvent::defaultPitch, {}});
    mixer.mix(output);
    expect(std::abs(output[1].left - center * (1 - 2 * 0x51c / 4096.f)) < 1e-6f,
           "positional sound uses its bank pitch");
    mixer.reset();
    emit({1, 4096, {}, 7});
    mixer.mix(std::span(output).first(1));
    expect(output[0].left == center, "tracked voice starts");
    emit({1, 2048, {}, 7});
    mixer.mix(output);
    expect(output[0].right == -center && output[1].right == -center / 2 && output[54].right == center,
           "pitch changes without restarting a loop");
    emit({1, 0, {}, 7});
    mixer.mix(output);
    expect(output[0].left == 0 && output[54].right == 0, "tracked voice stops");

    Listener listener(camera);
    auto rear = listener.gains({0, 0, -1024}, 1024, 256);
    expect(rear.left == 4097.f / 16384 && rear.right == -rear.left,
           "rear phase at attenuation transition");
    auto side = listener.gains({-1023, 0, 0}, 1023, 128);
    expect(side.left == 4097.f / 16384 && !side.right, "left channel and half level launch");
    auto far = listener.gains({0, 0, 12000}, 12000, 256);
    expect(!far.left && !far.right, "distant sound is silent");
    expect(dopplerPitch(4096, {0, 0, 1024}, {0, 0, 182}, {}) == 3072 &&
               dopplerPitch(4096, {0, 0, 1024}, {}, {0, 0, 273}) == 6144 &&
               dopplerPitch(4096, {0, 0, 1024}, {0, 0, -546}, {}) == 4096 &&
               dopplerPitch(4096, {0, 0, 1024}, {0, 0, -400}, {}) == 4096,
           "Doppler source, listener, zero divisor and out-of-range ratio");

    emit({1, 4096, {-1024, 0, 0}, 1, 132, SoundKind::Gun});
    mixer.mix(std::span(output).first(1));
    expect(output[0].left > 0 && output[0].right == 0, "first gun on left");
    emit({1, 4096, {1024, 0, 0}, 1, 132, SoundKind::Gun});
    mixer.mix(output);
    expect(output[0].right > 0 && output[0].left == 0, "same gun replaces earlier sound");

    // Make the third sample nonzero to distinguish removal from a silent tail.
    sample.pcm[2] = 4096;
    mixer.install(0, sample);
    auto& shot = combat.shots.emplace_back();
    shot.voice = 11;
    shot.contactCenter = {-1024, 0, 0};
    emit({carSoundBase, 4096, shot.contactCenter, shot.voice, 128, SoundKind::Projectile});
    mixer.mix(std::span(output).first(1));
    expect(output[0].left == .125f * 4097 / 16384 && output[0].right == 0, "projectile starts at left");
    combat.beginFrame();
    shot.contactCenter = {1024, 0, 0};
    mixer.step(bank, combat, camera);
    mixer.mix(std::span(output).first(1));
    expect(output[0].left == 0 && output[0].right == -.125f * 4097 / 16384,
           "projectile moves without restart");
    combat.shots.clear();
    mixer.step(bank, combat, camera);
    mixer.mix(output);
    expect(output[0].left == 0 && output[0].right == 0, "destroyed projectile stops");

    // The 25th source replaces the farthest of 24 other effects.
    combat.beginFrame();
    combat.sounds.push_back({1, 4096, {-2000, 0, 0}});
    for (int i = 0; i < 24; ++i)
        combat.sounds.push_back({1, 4096, {1000, 0, 0}, 0, 16});
    mixer.step(bank, combat, camera);
    mixer.mix(output);
    expect(!output[0].left && output[0].right > 0, "closest voices get the available channels");

    combat.tick = 255;
    emit({1, 4096, {}, 0, 256, SoundKind::Burst});
    mixer.mix(output);
    expect(output[1].left == -center * .9375f, "burst pitch follows the low eight bits of the frame");
    combat.tick = 127;
    emit({1, 4096, {}, 0, 256, SoundKind::Burst});
    mixer.mix(output);
    expect(output[1].right == -center, "burst pitch reaches its nominal rate at frame 128");
    bank.pop_back();
    try {
        decodeSample(bank, 5);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("Truncated VAB accepted");
}
