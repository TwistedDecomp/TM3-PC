#pragma once
#include "game/controls.hpp"
#include <SDL3/SDL.h>
namespace tm3 {
class Pad {
    SDL_Gamepad* pad = nullptr;

  public:
    Pad() = default;
    Pad(const Pad&) = delete;
    Pad& operator=(const Pad&) = delete;
    ~Pad();
    void refresh();
    bool active(SDL_JoystickID id) const;
    Controls read(const bool* keys = nullptr) const;
};
} // namespace tm3
