#pragma once
#include "assets/vab.hpp"
#include "assets/vehicle.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <map>
#include <memory>
#include <span>

namespace tm3 {
class EngineMixer {
  public:
    void select(const Bytes& bank, EngineSound settings);
    void collect() { pickupPosition = 0; }
    void install(size_t model, const Sample& sample) { clips[carSoundBase + model] = sample; }
    void trigger(const Bytes&, int sample, int pitch, float volume, unsigned voice = 0);
    void stopTracked() { tracked.clear(); }
    void mix(std::span<float> output, int shiftInput, bool engineOn = true);

  private:
    struct Voice {
        int sample = -1;
        double position = 0;
        float step = 0, gain = 0;
    };
    std::map<int, Sample> clips;
    std::map<unsigned, Voice> tracked;
    std::array<Voice, 16> voices{};
    size_t nextVoice = 0;
    EngineSound sound;
    Sample engine, pickup;
    double enginePosition = 0, pickupPosition = 0;
    float pitch = 0;
};

class Effects {
  public:
    void init(Disc& disc);
    void select(EngineSound settings);
    void collect() { mixer.collect(); }
    void install(size_t model, const Sample& sample) {
        if (stream)
            mixer.install(model, sample);
    }
    void trigger(int sample, int pitch, float distance, unsigned voice = 0);
    void stopTracked() { mixer.stopTracked(); }
    void update(int shiftInput, bool paused, bool engineOn = true);

  private:
    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream{nullptr,
                                                                               SDL_DestroyAudioStream};
    EngineMixer mixer;
    Bytes bank;
    bool paused = true;
};
} // namespace tm3
