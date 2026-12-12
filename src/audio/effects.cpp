#include "audio/effects.hpp"
#include "assets/scene.hpp"
#include <algorithm>
#include <array>

namespace tm3 {
namespace {
constexpr int rate = 44100;
constexpr int framesPerStep = rate / 60;
static_assert(sizeof(Stereo) == 2 * sizeof(float));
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

void EffectMixer::mix(std::span<Stereo> output) {
    std::fill(output.begin(), output.end(), Stereo{});
    size_t index = 0;
    for (auto& voice : voices) {
        auto& clip = clips.at(voice.event.sample);
        bool audible = index++ < 24;
        for (auto& pair : output) {
            float sample = play(clip, voice.position, voice.step, voice.loops());
            if (audible) {
                pair.left += sample * voice.gain.left;
                pair.right += sample * voice.gain.right;
            }
            if (voice.position >= clip.pcm.size())
                break;
        }
    }
    std::erase_if(voices, [&](const Voice& v) {
        return !v.loops() && v.position >= clips.at(v.event.sample).pcm.size();
    });
    for (auto& pair : output) {
        pair.left = std::clamp(pair.left, -1.f, 1.f);
        pair.right = std::clamp(pair.right, -1.f, 1.f);
    }
}

void Effects::init(Disc& disc) {
    if (!disc.contains("TM3.VAB")) {
        SDL_Log("No TM3.VAB, continuing without engine and pickup audio");
        return;
    }
    bank = disc.read("TM3.VAB");
    SDL_AudioSpec spec{SDL_AUDIO_F32, 2, rate};
    if (SDL_InitSubSystem(SDL_INIT_AUDIO))
        stream.reset(
            SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr));
    if (!stream) {
        SDL_Log("Continuing without effects: %s", SDL_GetError());
        return;
    }
    // The hardware can request more than one simulation step at once.
    // Queue one device buffer plus one step before starting or resuming.
    SDL_AudioSpec device{};
    int frames = 0;
    int buffer = framesPerStep;
    if (SDL_GetAudioDeviceFormat(SDL_GetAudioStreamDevice(stream.get()), &device, &frames) &&
        device.freq > 0 && frames > 0)
        buffer = int((int64_t(frames) * rate + device.freq - 1) / device.freq);
    prefillBytes = (buffer + framesPerStep) * int(sizeof(Stereo));
}

void Effects::select(const Scene& scene) {
    if (!stream)
        return;
    pause(true);
    mixer.reset();
    for (size_t i = 0; i < scene.models.size(); ++i)
        mixer.install(i, scene.models[i].specialSound);
    SDL_ClearAudioStream(stream.get());
}

void Effects::pause(bool pause) {
    if (!stream || paused == pause)
        return;
    if (pause)
        SDL_PauseAudioStreamDevice(stream.get());
    else {
        if (SDL_GetAudioStreamQueued(stream.get()) < prefillBytes)
            return;
        SDL_ResumeAudioStreamDevice(stream.get());
    }
    paused = pause;
}

void Effects::step(const Scene& scene, const Match& match, const Camera& camera) {
    if (!stream)
        return;
    // Render one block per simulation step, including catch-up frames. A
    // short-lived shot may begin and end between two window redraws.
    std::array<Stereo, framesPerStep> block;
    mixer.step(bank, scene, match, camera);
    mixer.mix(block);
    int queued = SDL_GetAudioStreamQueued(stream.get());
    if (queued >= prefillBytes + 2 * int(sizeof(block)))
        return;
    // Device and simulation clocks can drift. If the next device request
    // would leave less than one step, continue the voices for another block.
    int blocks = !paused && queued < prefillBytes - int(sizeof(block)) ? 2 : 1;
    for (int i = 0; i < blocks; ++i) {
        if (i)
            mixer.mix(block);
        if (queued < 0 || !SDL_PutAudioStreamData(stream.get(), block.data(), sizeof(block))) {
            SDL_Log("Disabling effects: %s", SDL_GetError());
            stream.reset();
            return;
        }
    }
}
} // namespace tm3
