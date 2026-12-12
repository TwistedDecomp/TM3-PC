#include "audio/effects.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace tm3 {
namespace {
float play(const Sample& sample, double& position, float step) {
    if (position >= sample.pcm.size())
        return 0;
    auto i = static_cast<size_t>(position);
    auto next = i + 1 < sample.pcm.size() ? i + 1 : sample.loop.value_or(i);
    float value = std::lerp(float(sample.pcm[i]), float(sample.pcm[next]), float(position - i));
    position += step;
    if (position >= sample.pcm.size() && sample.loop)
        position -= sample.pcm.size() - *sample.loop;
    return value / 32768.f;
}
} // namespace

void EngineMixer::select(const Bytes& bank, EngineSound settings) {
    sound = settings;
    engine = decodeSample(bank, sound.sample);
    if (!engine.loop)
        throw std::runtime_error("Missing engine loop");
    if (pickup.pcm.empty())
        pickup = decodeSample(bank, 5);
    enginePosition = 0;
    pickupPosition = pickup.pcm.size();
    pitch = sound.pitch;
}

void EngineMixer::mix(std::span<float> output, int shiftInput) {
    // vehicle_frame.c updates SPU pitch and volume from the driven wheels.
    auto scale = [&](int base, int factor) { return base + ((shiftInput * factor + 2048) >> 12); };
    float target = std::clamp(scale(sound.pitch, sound.pitchScale), 1, 16383);
    float gain = std::clamp(scale(sound.volume, sound.volumeScale) / 256.f, 0.f, 1.f);
    for (float& sample : output) {
        pitch += (target - pitch) * 0.002f;
        sample = gain * play(engine, enginePosition, pitch / 4096.f) +
                 0.5f * play(pickup, pickupPosition, 2000.f / 4096);
    }
}

void Effects::init(Disc& disc) {
    if (!disc.contains("TM3.VAB")) {
        SDL_Log("No TM3.VAB, continuing without engine and pickup audio");
        return;
    }
    bank = disc.read("TM3.VAB");
    SDL_AudioSpec spec{SDL_AUDIO_F32, 1, 44100};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        stream.reset(
            SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr));
    if (!stream)
        SDL_Log("Continuing without effects: %s", SDL_GetError());
}

void Effects::select(EngineSound settings) {
    if (!stream)
        return;
    mixer.select(bank, settings);
    SDL_ClearAudioStream(stream.get());
}

void Effects::update(int shiftInput, bool pause) {
    if (!stream)
        return;
    if (paused != pause) {
        if (pause)
            SDL_PauseAudioStreamDevice(stream.get());
        else
            SDL_ResumeAudioStreamDevice(stream.get());
        paused = pause;
    }
    if (paused)
        return;
    // Keep at most about 60 ms queued. SDL reports unconverted input bytes.
    std::array<float, 512> block;
    int queued = SDL_GetAudioStreamQueued(stream.get());
    for (; queued >= 0 && queued < 4 * int(sizeof(block)); queued += sizeof(block)) {
        mixer.mix(block, shiftInput);
        if (!SDL_PutAudioStreamData(stream.get(), block.data(), sizeof(block))) {
            SDL_Log("Disabling effects: %s", SDL_GetError());
            stream.reset();
            break;
        }
    }
}
} // namespace tm3
