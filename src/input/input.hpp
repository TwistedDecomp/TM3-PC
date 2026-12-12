#pragma once
#include "game/controls.hpp"
#include <SDL3/SDL.h>
namespace tm3 {
enum class Action {
    None,
    Quit,
    Fullscreen,
    Respawn,
    Camera,
    CycleItem,
    PreviousWorld,
    NextWorld,
    NextCar
};

class Pad {
    SDL_Gamepad* pad = nullptr;
    unsigned keyMask = 0, padMask = 0;

  public:
    Pad() = default;
    Pad(const Pad&) = delete;
    Pad& operator=(const Pad&) = delete;
    ~Pad();
    void refresh();
    void open(SDL_JoystickID);
    bool active(SDL_JoystickID id) const;
    Action action(const SDL_Event&) const;
    Controls read(const bool* keys = nullptr);
};
} // namespace tm3
