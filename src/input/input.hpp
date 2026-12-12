#pragma once
#include "game/controls.hpp"
#include "input/rumble.hpp"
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
    Rumble rumble;
    Motors sent{};
    int refreshIn = 0;
    bool hasRumble = false;
    void close();
    unsigned keyMask = 0, padMask = 0;

  public:
    Pad() = default;
    Pad(const Pad&) = delete;
    Pad& operator=(const Pad&) = delete;
    ~Pad();
    void refresh();
    void updateRumble(const RumblePresets&, std::span<const uint8_t> requests);
    void stopRumble();
    void open(SDL_JoystickID);
    bool active(SDL_JoystickID id) const;
    Action action(const SDL_Event&) const;
    Controls read(const bool* keys = nullptr);
};
} // namespace tm3
