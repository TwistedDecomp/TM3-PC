#include "audio/effects.hpp"
#include <algorithm>
#include <array>
#include <cmath>
#include <stdexcept>

namespace tm3 {
namespace {
float play(const Sample& sample, double& position, float step, bool looping = true) {
    if (position >= sample.pcm.size())
        return 0;
    auto i = static_cast<size_t>(position);
    auto next = i + 1 < sample.pcm.size() ? i + 1 : looping ? sample.loop.value_or(i) : i;
    float value = std::lerp(float(sample.pcm[i]), float(sample.pcm[next]), float(position - i));
    position += step;
    if (position >= sample.pcm.size() && looping && sample.loop)
        position -= sample.pcm.size() - *sample.loop;
    return value / 32768.f;
}
} // namespace

void EngineMixer::select(const Bytes& bank, EngineSound settings) {
    stopTracked();
    voices = {};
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

void EngineMixer::trigger(const Bytes& bank, int sample, int pitch, float volume, unsigned voice) {
    if (voice && !pitch) {
        tracked.erase(voice);
        return;
    }
    if (!clips.contains(sample))
        clips.emplace(sample, decodeSample(bank, sample));
    if (voice) {
        auto& active = tracked[voice];
        active.sample = sample;
        active.step = pitch / 4096.f;
        active.gain = volume;
        return;
    }
    voices[nextVoice] = {sample, 0, pitch / 4096.f, volume};
    nextVoice = (nextVoice + 1) % voices.size();
}
void EngineMixer::mix(std::span<float> output, int shiftInput, bool engineOn) {
    // vehicle_frame.c updates SPU pitch and volume from the driven wheels.
    auto scale = [&](int base, int factor) { return base + ((shiftInput * factor + 2048) >> 12); };
    float target = std::clamp(scale(sound.pitch, sound.pitchScale), 1, 16383);
    float gain = std::clamp(scale(sound.volume, sound.volumeScale) / 256.f, 0.f, 1.f);
    if (!engineOn)
        gain = 0;
    for (float& sample : output) {
        pitch += (target - pitch) * 0.002f;
        sample = gain * play(engine, enginePosition, pitch / 4096.f) +
                 0.5f * play(pickup, pickupPosition, 2000.f / 4096);
    }
    for (auto& [id, voice] : tracked) {
        auto& clip = clips.at(voice.sample);
        for (auto& sample : output)
            sample += play(clip, voice.position, voice.step) * voice.gain;
    }
    for (auto& voice : voices) {
        if (voice.sample < 0)
            continue;
        auto& clip = clips.at(voice.sample);
        for (float& sample : output) {
            sample += play(clip, voice.position, voice.step, false) * voice.gain;
            if (voice.position >= clip.pcm.size()) {
                voice.sample = -1;
                break;
            }
        }
    }
    for (auto& sample : output)
        sample = std::clamp(sample, -1.f, 1.f);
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

void Effects::trigger(int sample, int pitch, float distance, unsigned voice) {
    if (stream && (voice || distance < 12000))
        mixer.trigger(bank, sample, pitch, distance < 12000 ? 0.45f / (1.f + distance / 1600.f) : 0,
                      voice);
}

void Effects::update(int shiftInput, bool pause, bool engineOn) {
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
        mixer.mix(block, shiftInput, engineOn);
        if (!SDL_PutAudioStreamData(stream.get(), block.data(), sizeof(block))) {
            SDL_Log("Disabling effects: %s", SDL_GetError());
            stream.reset();
            break;
        }
    }
}
} // namespace tm3
