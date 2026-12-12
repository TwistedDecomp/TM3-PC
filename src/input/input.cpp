#include "input/input.hpp"
#include "game/battle/commands.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
Pad::~Pad() { close(); }
void Pad::stopRumble() {
    if (pad && sent != Motors{})
        SDL_RumbleGamepad(pad, 0, 0, 0);
    sent = {};
    rumble = {};
    refreshIn = 0;
}
void Pad::updateRumble(const RumblePresets& presets, std::span<const uint8_t> requests) {
    if (!hasRumble)
        return;
    auto output = rumble.update(presets, requests);
    // Refresh sustained effects before SDL's timeout. A stalled application
    // leaves at most 100 ms of output on the device.
    if (output == sent && (output == Motors{} || --refreshIn > 0))
        return;
    SDL_RumbleGamepad(pad, output.low, output.high, output == Motors{} ? 0 : 100);
    sent = output;
    refreshIn = 3;
}
void Pad::close() {
    stopRumble();
    if (pad)
        SDL_CloseGamepad(pad);
    hasRumble = false;
    pad = nullptr;
    padMask = 0;
}
void Pad::open(SDL_JoystickID id) {
    close();
    pad = SDL_OpenGamepad(id);
    hasRumble = pad && SDL_GetBooleanProperty(SDL_GetGamepadProperties(pad),
                                              SDL_PROP_GAMEPAD_CAP_RUMBLE_BOOLEAN, false);
}
void Pad::refresh() {
    if (pad && SDL_GamepadConnected(pad))
        return;
    close();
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
        {SDL_SCANCODE_ESCAPE, SDL_GAMEPAD_BUTTON_INVALID, Action::Quit},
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
    if (button && SDL_GetGamepadButton(pad, SDL_GAMEPAD_BUTTON_BACK)) {
        if (event.gbutton.button == SDL_GAMEPAD_BUTTON_DPAD_UP)
            return Action::None;
        if (event.gbutton.button == SDL_GAMEPAD_BUTTON_START)
            return Action::Quit;
    }
    for (auto binding : bindings) {
        if ((key && event.key.scancode == binding.key) ||
            (button && event.gbutton.button == binding.button))
            return binding.action;
    }
    return Action::None;
}

Controls Pad::read(const bool* keys) {
    auto key = [&](SDL_Scancode k) { return keys && keys[k]; };
    auto button = [&](SDL_GamepadButton b) { return pad && SDL_GetGamepadButton(pad, b); };
    auto axis = [&](SDL_GamepadAxis a) {
        return pad ? std::clamp(SDL_GetGamepadAxis(pad, a) / 32767.f, -1.f, 1.f) : 0.f;
    };
    auto trigger = [&](SDL_GamepadAxis a) { return int(std::round(std::max(0.f, axis(a)) * 15)); };
    float x = axis(SDL_GAMEPAD_AXIS_LEFTX);
    int steer = std::round(std::copysign(std::max(0.f, std::abs(x) - 0.17f) / 0.83f, x) * 16);
    bool keyboardCommand = key(SDL_SCANCODE_LALT);
    bool padCommand = button(SDL_GAMEPAD_BUTTON_BACK);
    // Latch each command direction until release, even when the modifier
    // is released first. Down must not turn into a jump after a rear attack.
    auto mask = [&](Direction dir, SDL_Scancode k, SDL_GamepadButton b) {
        if (!key(k))
            keyMask &= ~dir;
        else if (keyboardCommand)
            keyMask |= dir;
        if (!button(b))
            padMask &= ~dir;
        else if (padCommand)
            padMask |= dir;
    };
    mask(Up, SDL_SCANCODE_UP, SDL_GAMEPAD_BUTTON_DPAD_UP);
    mask(Down, SDL_SCANCODE_DOWN, SDL_GAMEPAD_BUTTON_DPAD_DOWN);
    mask(Left, SDL_SCANCODE_LEFT, SDL_GAMEPAD_BUTTON_DPAD_LEFT);
    mask(Right, SDL_SCANCODE_RIGHT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT);
    bool arrowLeft = (key(SDL_SCANCODE_LEFT) && !(keyMask & Left)) ||
                     (button(SDL_GAMEPAD_BUTTON_DPAD_LEFT) && !(padMask & Left));
    bool arrowRight = (key(SDL_SCANCODE_RIGHT) && !(keyMask & Right)) ||
                      (button(SDL_GAMEPAD_BUTTON_DPAD_RIGHT) && !(padMask & Right));
    bool left = key(SDL_SCANCODE_A) || arrowLeft;
    bool right = key(SDL_SCANCODE_D) || arrowRight;
    if (right || left)
        steer = (right - left) * 16;
    bool go = key(SDL_SCANCODE_W) || (key(SDL_SCANCODE_UP) && !(keyMask & Up)) ||
              button(SDL_GAMEPAD_BUTTON_SOUTH);
    bool back = key(SDL_SCANCODE_S) || (key(SDL_SCANCODE_DOWN) && !(keyMask & Down)) ||
                button(SDL_GAMEPAD_BUTTON_EAST);
    return {
        steer,
        go ? 15 : trigger(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER),
        back ? 15 : trigger(SDL_GAMEPAD_AXIS_LEFT_TRIGGER),
        key(SDL_SCANCODE_SPACE) || button(SDL_GAMEPAD_BUTTON_WEST),
        key(SDL_SCANCODE_B) || button(SDL_GAMEPAD_BUTTON_RIGHT_STICK),
        key(SDL_SCANCODE_LSHIFT) || key(SDL_SCANCODE_RSHIFT) || button(SDL_GAMEPAD_BUTTON_LEFT_STICK),
        key(SDL_SCANCODE_J) || (!(padMask & Down) && button(SDL_GAMEPAD_BUTTON_DPAD_DOWN)),
        key(SDL_SCANCODE_LCTRL) || key(SDL_SCANCODE_RCTRL) || button(SDL_GAMEPAD_BUTTON_LEFT_SHOULDER),
        key(SDL_SCANCODE_F) || button(SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER),
        -1,
        padMask | keyMask};
}
} // namespace tm3
