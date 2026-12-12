#include "audio/effects.hpp"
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
    auto sample = decodeSample(bank, 1);
    expect(sample.loop == 0 && sample.pcm.size() == 28, "loop flag");
    expect(sample.pcm[0] == 4096 && sample.pcm[1] == -4096 && sample.pcm[2] == 0, "ADPCM nibble order");
    bank[start] = 0x10;
    expect(decodeSample(bank, 0).pcm[1] == -256, "ADPCM predictor history");
    EngineMixer mixer;
    mixer.select(bank, {1, 4096, 4096, 128, 0});
    std::array<float, 56> output;
    mixer.mix(output, 0);
    expect(output[0] == 0.0625f && output[28] == output[0], "seamless engine loop");
    mixer.collect();
    mixer.mix(output, 0);
    expect(output[0] == 0.125f, "pickup mix");
    mixer.trigger(bank, 1, 4096, 0.5f);
    mixer.mix(output, 0, false);
    expect(output[0] == .0625f && output[28] == 0, "one-shot sound over silent engine");
    mixer.install(0, sample);
    mixer.trigger(bank, carSoundBase, 4096, 0.5f);
    mixer.mix(output, 0, false);
    expect(output[0] == .0625f && output[28] == 0, "special ends even with a loop marker");
    mixer.trigger(bank, carSoundBase, 4096, 0.5f);
    mixer.select(bank, {1, 4096, 4096, 128, 0});
    mixer.mix(output, 0, false);
    expect(output[0] == 0, "restart drops old voices");
    mixer.trigger(bank, 1, 4096, .5f, 7);
    mixer.mix(std::span(output).first(1), 0, false);
    expect(output[0] == .0625f, "tracked voice starts");
    mixer.trigger(bank, 1, 2048, .5f, 7);
    mixer.mix(output, 0, false);
    expect(output[0] == -.0625f && output[1] == -.03125f && output[54] == .0625f,
           "pitch changes without restarting a loop");
    mixer.trigger(bank, 1, 0, 0, 7);
    mixer.mix(output, 0, false);
    expect(output[0] == 0 && output[54] == 0, "tracked voice stops");
    bank.pop_back();
    try {
        decodeSample(bank, 5);
    } catch (const std::runtime_error&) {
        return;
    }
    throw std::runtime_error("Truncated VAB accepted");
}
