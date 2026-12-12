#pragma once
#include "assets/disc.hpp"
#include <SDL3/SDL.h>
#include <memory>

namespace tm3 {
// Split-track CUE audio is stereo signed 16-bit PCM at 44.1 kHz.
class Music {
  public:
    void play(const Disc& disc, size_t world);
    void update(bool paused);
    bool playing() const;

  private:
    std::unique_ptr<SDL_AudioStream, decltype(&SDL_DestroyAudioStream)> stream{nullptr,
                                                                               SDL_DestroyAudioStream};
    std::ifstream file;
    std::streamoff start = 0;
    bool paused = false;
};
} // namespace tm3
