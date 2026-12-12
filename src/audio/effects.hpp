#pragma once
#include "assets/vab.hpp"
#include "assets/vehicle.hpp"
#include "audio/spatial.hpp"
#include "game/battle/sound.hpp"
#include <SDL3/SDL.h>
#include <array>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <vector>

namespace tm3 {
struct Combat;
struct Scene;
class Match;
SoundEvent engineSound(EngineSound, unsigned id, glm::vec3 position, int shiftInput, bool alive);
class EffectMixer {
  public:
    void reset();
    void step(const Bytes&, const Scene&, const Match&, const Camera&);
    void install(size_t model, const Sample& sample) { clips[carSoundBase + model] = sample; }
    void step(const Bytes&, const Combat&, const Camera&);
    void mix(std::span<Stereo> output);

  private:
    struct Voice {
        SoundEvent event;
        std::array<glm::ivec3, 2> previous;
        double position = 0;
        int distance = 0;
        float step = 0;
        Stereo gain{};
        bool loops() const {
            return event.voice && (event.kind == SoundKind::Point || event.kind == SoundKind::Engine);
        }
    };
    void stopTracked();
    void trigger(const Bytes&, SoundEvent, unsigned tick);
    std::map<int, Sample> clips;
    std::vector<Voice> voices;
    std::array<std::optional<glm::ivec3>, 2> eyes;
};

class Effects {
  public:
    void init(Disc& disc);
    void select(const Scene&);
    void step(const Scene&, const Match&, const Camera&);
    void pause(bool);

  private:
    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream{nullptr,
                                                                               SDL_DestroyAudioStream};
    EffectMixer mixer;
    Bytes bank;
    int prefillBytes = 0;
    bool paused = true;
};
} // namespace tm3
