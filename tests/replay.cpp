#include "app/window.hpp"
#include "game/battle/match.hpp"
#include "input/input.hpp"
#include "pilot.hpp"
#include "render/renderer.hpp"
#include "test.hpp"
#include <cmath>
#include <cstdlib>
#include <iostream>
#include <optional>

using namespace tm3;
namespace {
// Drive through the same input adapter as the application. This test never
// changes vehicle state, item counts, random rolls, spawns or terrain.
Controls read(Pad& pad, SDL_Joystick* stick, Controls u) {
    if (stick) {
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFTX, u.steer * 2047);
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_RIGHT_TRIGGER, u.throttle ? 32767 : -32768);
        SDL_SetJoystickVirtualAxis(stick, SDL_GAMEPAD_AXIS_LEFT_TRIGGER, u.reverse ? 32767 : -32768);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_WEST, u.brake);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_LEFT_STICK, u.turbo);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_RIGHT_STICK, u.lookBack);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, u.primary);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, u.secondary);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_BACK, u.directions != 0);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_UP, u.directions & Up);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_LEFT, u.directions & Left);
        SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_DPAD_RIGHT, u.directions & Right);
        SDL_UpdateGamepads();
        SDL_FlushEvents(SDL_EVENT_FIRST, SDL_EVENT_LAST);
        return pad.read();
    }
    bool keys[SDL_SCANCODE_COUNT]{};
    keys[SDL_SCANCODE_A] = u.steer < 0;
    keys[SDL_SCANCODE_D] = u.steer > 0;
    keys[SDL_SCANCODE_W] = u.throttle;
    keys[SDL_SCANCODE_S] = u.reverse;
    keys[SDL_SCANCODE_SPACE] = u.brake;
    keys[SDL_SCANCODE_B] = u.lookBack;
    keys[SDL_SCANCODE_LSHIFT] = u.turbo;
    keys[SDL_SCANCODE_LCTRL] = u.primary;
    keys[SDL_SCANCODE_F] = u.secondary;
    keys[SDL_SCANCODE_LALT] = u.directions != 0;
    keys[SDL_SCANCODE_UP] = u.directions & Up;
    keys[SDL_SCANCODE_LEFT] = u.directions & Left;
    keys[SDL_SCANCODE_RIGHT] = u.directions & Right;
    return pad.read(keys);
}
struct Capture {
    Motors last;
    bool high = false, low = false, ramp = false;
};
bool SDLCALL captureRumble(void* data, Uint16 low, Uint16 high) {
    auto& capture = *static_cast<Capture*>(data);
    capture.high |= high == 65535;
    capture.low |= low > 0;
    capture.ramp |= low > 0 && low < capture.last.low;
    capture.last = {low, high};
    return true;
}
void replay(Scene& scene, SDL_Joystick* stick, Renderer* renderer, const RumblePresets& presets,
            Capture* capture = nullptr) {
    Pad pad;
    if (stick)
        pad.open(SDL_GetJoystickID(stick));
    Match match(scene);
    Camera camera;
    auto render = [&] {
        if (!renderer)
            return;
        renderer->draw(scene, match, camera, 1280, 720);
        renderer->checkFrame(1280, 720);
    };
    enum class Run { Attack, Coast, Idle };
    for (auto run : {Run::Attack, Run::Coast, Run::Idle}) {
        Pilot pilot;
        int freezeStep = 0;
        bool frozeOpponent = false;
        int pickups = 0, damage = 0, seconds = 0, respawns = 0;
        for (int frame = 0; frame < 60 * 300 && match.outcome == Outcome::Playing; ++frame) {
            auto input = run == Run::Attack ? pilot.decide(match) : Controls{};
            auto& car = match.drivers.front();
            if (run == Run::Coast)
                input.throttle = frame < 120 ? 15 : 0;
            if (run == Run::Attack && car.vitals.alive() && !car.frozen && match.target >= 0) {
                auto delta = match.drivers[match.target].position - car.position;
                auto gap = glm::length(delta);
                bool aligned = glm::dot(car.forward(), delta) > .9f * gap;
                if (freezeStep ||
                    (pilot.gotPickup && car.specialEnergy >= 1600 && gap < 3000 && aligned)) {
                    constexpr unsigned freeze[]{Left, Right, Up};
                    input.directions = freeze[freezeStep];
                    freezeStep = (freezeStep + 1) % 3;
                }
            } else
                freezeStep = 0;
            int before = match.drivers.front().vitals.health;
            auto actual = read(pad, stick, input);
            expect(actual.steer == input.steer && actual.throttle == input.throttle &&
                       actual.reverse == input.reverse && actual.lookBack == input.lookBack &&
                       actual.brake == input.brake && actual.turbo == input.turbo &&
                       actual.primary == input.primary && actual.secondary == input.secondary &&
                       actual.directions == input.directions,
                   "input mismatch");
            match.step(scene, actual);
            pad.updateRumble(presets, match.drivers.front().rumbleRequests);
            for (size_t i = 1; i < match.drivers.size(); ++i)
                frozeOpponent |= match.drivers[i].frozen > 0;
            for (const auto& car : match.drivers)
                expect(!car.fallen && std::isfinite(glm::length(car.position)),
                       "vehicle left the arena");
            const auto& player = match.drivers.front();
            if (match.respawned || match.teleported)
                camera.reset();
            camera.update(scene, player, actual.lookBack);
            if (frame % 120 == 0 || match.collected || match.respawned || match.teleported ||
                player.vitals.respawn == 290 || match.outcome != Outcome::Playing)
                render();
            if (before && !match.drivers.front().vitals.alive())
                expect(!match.messages.lines().empty() && !match.combat.debris.empty(),
                       "player destruction");
            pickups += match.collected;
            respawns += match.respawned;
            damage += std::max(0, before - match.drivers.front().vitals.health);
            seconds = frame / 60;
        }
        std::cout << (stick ? "gamepad " : "keyboard ")
                  << (run == Run::Attack  ? "attack "
                      : run == Run::Coast ? "coast "
                                          : "idle ")
                  << (match.outcome == Outcome::Victory  ? "victory"
                      : match.outcome == Outcome::Defeat ? "defeat"
                                                         : "timeout")
                  << " after " << seconds << "s, " << damage << " damage, " << pickups << " pickups, "
                  << respawns << " respawns\n";
        expect(match.outcome != Outcome::Playing && damage > 0, "round outcome");
        if (run == Run::Attack)
            expect(match.outcome == Outcome::Victory && pickups > 0 && frozeOpponent &&
                       match.opponents() == 0,
                   "pickup, Freeze and elimination");
        // A coasting player can survive both opponents through ram damage.
        // Separately require the CPUs to defeat an idle player at spawn.
        if (run == Run::Idle)
            expect(match.outcome == Outcome::Defeat, "CPU elimination at spawn");
        if (run != Run::Attack)
            expect(respawns == 2, "two reserve lives");
        SDL_Event event{};
        if (stick) {
            expect(SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_START, true), "press Start");
            SDL_UpdateGamepads();
            expect(SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_GAMEPAD_BUTTON_DOWN,
                                  SDL_EVENT_GAMEPAD_BUTTON_DOWN) == 1,
                   "Start event");
            SDL_SetJoystickVirtualButton(stick, SDL_GAMEPAD_BUTTON_START, false);
            SDL_UpdateGamepads();
        } else {
            event.type = SDL_EVENT_KEY_DOWN;
            event.key.scancode = SDL_SCANCODE_R;
            expect(SDL_PushEvent(&event), "press R");
            expect(SDL_PeepEvents(&event, 1, SDL_GETEVENT, SDL_EVENT_KEY_DOWN, SDL_EVENT_KEY_DOWN) == 1,
                   "R event");
        }
        expect(pad.action(event) == Action::Respawn, "restart input");
        if (capture) {
            expect(capture->high && capture->low && capture->ramp,
                   "both gamepad motors and a descending ramp");
            if (match.outcome == Outcome::Defeat)
                expect(capture->last == Motors{65535, 65535}, "destruction overrides combat feedback");
            pad.stopRumble();
            expect(capture->last == Motors{}, "restart stops both motors");
            *capture = {};
        }
        match.restart(scene);
        camera.reset();
        camera.update(scene, match.drivers.front(), false);
        render();
        expect(match.outcome == Outcome::Playing && match.opponents() == 2 &&
                   match.drivers[0].vitals.reserves == 2 && match.combat.shots.empty() &&
                   match.combat.debris.empty() && match.messages.lines().empty(),
               "clean restart");
        if (run == Run::Idle) {
            Controls input;
            input.throttle = 15;
            auto origin = match.drivers.front().position;
            for (int i = 0; i < 60; i++)
                match.step(scene, read(pad, stick, input));
            expect(match.outcome == Outcome::Playing &&
                       glm::distance(origin, match.drivers.front().position) > 10,
                   "drive again after defeat");
        }
    }
}
} // namespace
int main(int argc, char** argv) {
    if (argc > 2 || (argc == 2 && std::string_view(argv[1]) != "--render")) {
        std::cerr << "Usage: tm3_replay [--render]\n";
        return 1;
    }
    auto path = std::getenv("TM3_DATA");
    if (!path || !*path)
        return 2;
    try {
        Disc disc(path);
        auto s = loadScene(disc, 0, 0, true);
        bool render = argc == 2;
        SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
        expect(SDL_Init(SDL_INIT_GAMEPAD | (render ? SDL_INIT_VIDEO : 0)), "SDL init");
        std::optional<Window> window;
        std::optional<Renderer> renderer;
        if (render) {
            window.emplace(true);
            renderer.emplace().upload(s);
        }
        replay(s, nullptr, render ? &*renderer : nullptr, disc.rumble);
        Capture capture;
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.name = "TM3 replay";
        desc.userdata = &capture;
        desc.Rumble = captureRumble;
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        auto id = SDL_AttachVirtualJoystick(&desc);
        auto stick = SDL_OpenJoystick(id);
        expect(stick, "virtual gamepad");
        replay(s, stick, render ? &*renderer : nullptr, disc.rumble, &capture);
        renderer.reset();
        window.reset();
        SDL_CloseJoystick(stick);
        SDL_DetachVirtualJoystick(id);
        SDL_Quit();
        return 0;
    } catch (const std::exception& e) {
        std::cerr << e.what() << " " << SDL_GetError() << "\n";
        SDL_Quit();
        return 1;
    }
}
