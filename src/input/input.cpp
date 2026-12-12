#include "input/input.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
Pad::~Pad() {
    if (pad)
        SDL_CloseGamepad(pad);
}
void Pad::open(SDL_JoystickID id) {
    if (pad)
        SDL_CloseGamepad(pad);
    pad = SDL_OpenGamepad(id);
}
void Pad::refresh() {
    if (pad && SDL_GamepadConnected(pad))
        return;
    if (pad)
        SDL_CloseGamepad(pad);
    pad = nullptr;
    int n = 0;
    auto ids = SDL_GetGamepads(&n);
    for (int i = 0; i < n && !pad; i++)
        open(ids[i]);
    SDL_free(ids);
    if (pad)
        SDL_Log("Gamepad: %s", SDL_GetGamepadName(pad));
}

bool Pad::active(SDL_JoystickID id) const { return pad && SDL_GetGamepadID(pad) == id; }

Action Pad::action(const SDL_Event& event) const {
    constexpr struct {
        SDL_Scancode key;
        SDL_GamepadButton button;
        Action action;
    } bindings[] = {
        {SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_BACK, Action::Quit},
        {SDL_SCANCODE_F11, SDL_GAMEPAD_BUTTON_INVALID, Action::Fullscreen},
        {SDL_SCANCODE_R, SDL_GAMEPAD_BUTTON_START, Action::Respawn},
        {SDL_SCANCODE_V, SDL_GAMEPAD_BUTTON_DPAD_UP, Action::Camera},
        {SDL_SCANCODE_TAB, SDL_GAMEPAD_BUTTON_NORTH, Action::CycleItem},
        {SDL_SCANCODE_Q, SDL_GAMEPAD_BUTTON_INVALID, Action::PreviousWorld},
        {SDL_SCANCODE_E, SDL_GAMEPAD_BUTTON_INVALID, Action::NextWorld},
        {SDL_SCANCODE_C, SDL_GAMEPAD_BUTTON_INVALID, Action::NextCar},
    };
    bool key = event.type == SDL_EVENT_KEY_DOWN && !event.key.repeat;
    bool button = event.type == SDL_EVENT_GAMEPAD_BUTTON_DOWN && active(event.gbutton.which);
    for (auto binding : bindings) {
        if ((key && event.key.scancode == binding.key) ||
            (button && event.gbutton.button == binding.button))
            return binding.action;
    }
    return Action::None;
}

Controls Pad::read(const bool* keys) const {
    auto key = [&](SDL_Scancode k) { return keys && keys[k]; };
    auto button = [&](SDL_GamepadButton b) { return pad && SDL_GetGamepadButton(pad, b); };
    auto axis = [&](SDL_GamepadAxis a) {
        return pad ? std::clamp(SDL_GetGamepadAxis(pad, a) / 32767.f, -1.f, 1.f) : 0.f;
    };
    auto trigger = [&](SDL_GamepadAxis a) { return int(std::round(std::max(0.f, axis(a)) * 15)); };
    float x = axis(SDL_GAMEPAD_AXIS_LEFTX);
    int steer = std::round(std::copysign(std::max(0.f, std::abs(x) - 0.17f) / 0.83f, x) * 16);
    bool left = key(SDL_SCANCODE_A) || key(SDL_SCANCODE_LEFT) || button(SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    bool right = key(SDL_SCANCODE_D) || key(SDL_SCANCODE_RIGHT) || button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    if (right || left)
        steer = (right - left) * 16;
    bool go = key(SDL_SCANCODE_W) || key(SDL_SCANCODE_UP) || button(SDL_GAMEPAD_BUTTON_SOUTH);
    bool back = key(SDL_SCANCODE_S) || key(SDL_SCANCODE_DOWN) || button(SDL_GAMEPAD_BUTTON_EAST);
    return {
        steer,
        go ? 15 : trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER),
        back ? 15 : trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
        key(SDL_SCANCODE_SPACE) || button(SDL_GAMEPAD_BUTTON_WEST),
        key(SDL_SCANCODE_B) || button(SDL_GAMEPAD_BUTTON_RIGHT_STICK),
        key(SDL_SCANCODE_LSHIFT) || key(SDL_SCANCODE_RSHIFT) || button(SDL_GAMEPAD_BUTTON_LEFT_STICK),
        key(SDL_SCANCODE_J) || button(SDL_GAMEPAD_BUTTON_DPAD_DOWN),
        key(SDL_SCANCODE_LCTRL) || key(SDL_SCANCODE_RCTRL) || button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER),
        key(SDL_SCANCODE_F) || button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER)};
}
} // namespace tm3
