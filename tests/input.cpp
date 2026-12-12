#include "input/input.hpp"
#include "test.hpp"
#include <iostream>
using namespace tm3;
void testInput() {
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    expect(SDL_Init(SDL_INIT_GAMEPAD), "SDL input init");
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.name = "TM3 test controller";
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    auto id = SDL_AttachVirtualJoystick(&desc);
    expect(id != 0, "attach gamepad");
    auto joy = SDL_OpenJoystick(id);
    expect(joy, "open virtual joystick");
    Pad pad;
    pad.refresh();
    SDL_Event event{};
    event.type = SDL_EVENT_KEY_DOWN;
    event.key.scancode = SDL_SCANCODE_V;
    expect(pad.action(event) == Action::Camera, "keyboard camera");
    event.key.repeat = true;
    expect(pad.action(event) == Action::None, "ignore key repeat");
    if (pad.active(id)) {
        event.type = SDL_EVENT_GAMEPAD_BUTTON_DOWN;
        event.gbutton.button = SDL_GAMEPAD_BUTTON_DPAD_UP;
        event.gbutton.which = id;
        expect(pad.action(event) == Action::Camera, "gamepad camera");
        event.gbutton.which = 0;
        expect(pad.action(event) == Action::None, "ignore inactive gamepad");
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, -32768);
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_WEST, true);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_DPAD_DOWN, true);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_LEFT_STICK, true);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_RIGHT_STICK, true);
        SDL_UpdateGamepads();
        auto input = pad.read();
        expect(input.steer == -16 && input.throttle == 15 && input.reverse == 0 && input.brake &&
                   input.turbo && input.lookBack && input.jump,
               "gamepad input");
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, 1024);
        SDL_UpdateGamepads();
        expect(pad.read().steer == 0, "stick dead zone");
    } else {
        // A physical controller may already occupy the first slot.
        expect(SDL_IsGamepad(id) && SDL_HasGamepad(), "virtual gamepad mapping");
        std::cout << "Other controller active, skipping virtual axis assertions\n";
    }
    SDL_CloseJoystick(joy);
    expect(SDL_DetachVirtualJoystick(id), "remove gamepad");
    pad.refresh();
    expect(!pad.active(id), "disconnect");
    bool keys[SDL_SCANCODE_COUNT]{};
    keys[SDL_SCANCODE_W] = keys[SDL_SCANCODE_D] = true;
    keys[SDL_SCANCODE_LSHIFT] = keys[SDL_SCANCODE_B] = keys[SDL_SCANCODE_J] = true;
    expect(pad.read(keys).turbo && pad.read(keys).lookBack && pad.read(keys).jump,
           "keyboard turbo and look-back");
    expect(pad.read(keys).throttle == 15 && pad.read(keys).steer == 16, "keyboard fallback");
}
