#pragma once
#include "assets/vab.hpp"
#include "assets/vehicle.hpp"
#include <SDL3/SDL.h>
#include <memory>
#include <span>

namespace tm3 {
class EngineMixer {
  public:
    void select(const Bytes& bank, EngineSound settings);
    void collect() { pickupPosition = 0; }
    void mix(std::span<float> output, int shiftInput);

  private:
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
    void update(int shiftInput, bool paused);

  private:
    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream{nullptr,
                                                                               SDL_DestroyAudioStream};
    EngineMixer mixer;
    Bytes bank;
    bool paused = true;
};
} // namespace tm3
