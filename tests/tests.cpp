#include "game/drive.hpp"
#include "input/input.hpp"
#include <cmath>
#include <iostream>
#include <stdexcept>

namespace {
using namespace tm3;
void expect(bool ok, const char* why) {
    if (!ok)
        throw std::runtime_error(why);
}

void testDrive() {
    Scene s;
    s.initialTorque = 16000000;
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    Face floor{{0, 1, 0},
               {{{-10000, 0, 10000}, {10000, 0, 10000}, {10000, 0, -10000}, {-10000, 0, -10000}}},
               4};
    s.collision.push_back(floor);
    Face upper = floor;
    for (auto& v : upper.vertices)
        v.y = 20;
    s.collision.push_back(upper);
    auto hit = trace(s, {0, 100, 0}, {0, -100, 0});
    expect(hit.found && std::abs(hit.fraction - 0.4f) < 0.0001f, "nearest hit");
    expect(!trace(s, {0, -50, 0}, {0, 50, 0}).found, "back face");
    expect(!trace(s, {10001, 100, 0}, {10001, -100, 0}).found, "outside face");
    Driver d;
    d.reset(s, 0);
    expect(std::abs(d.position.y - 20) < 0.01f, "spawn height");
    for (int i = 0; i < 30; i++)
        d.step(s, {0, 15});
    expect(d.position.z < -200 && d.speed > 0, "advance");
    for (int i = 0; i < 15; i++)
        d.step(s, {16, 15});
    expect(d.yaw > 0 && d.position.x > 0, "steer right");
    for (int i = 0; i < 20; i++)
        d.step(s, {0, 0, 0, true});
    expect(d.speed == 0, "brake");
    d.step(s, {0, 0, 15});
    expect(d.speed < 0, "reverse");
}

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
    if (pad.active(id)) {
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFTX, -32768);
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, 32767);
        SDL_SetJoystickVirtualAxis(joy, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, -32768);
        SDL_SetJoystickVirtualButton(joy, SDL_GAMEPAD_BUTTON_WEST, true);
        SDL_UpdateGamepads();
        auto input = pad.read();
        expect(input.steer == -16 && input.throttle == 15 && input.reverse == 0 && input.brake,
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
    expect(pad.read(keys).throttle == 15 && pad.read(keys).steer == 16, "keyboard fallback");
}

void testMalformed() {
    Scene s;
    for (bool car : {false, true}) {
        bool failed = false;
        try {
            if (car)
                loadCar(s, Bytes(32, 255), "TEST");
            else
                loadTerrain(s, Bytes(32, 255));
        } catch (const std::runtime_error&) {
            failed = true;
        }
        expect(failed, "reject malformed input");
    }
}
} // namespace
int main() {
    try {
        testDrive();
        testMalformed();
        testInput();
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << " " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
}
