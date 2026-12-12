#include "app/window.hpp"
#include "game/battle/match.hpp"
#include "input/input.hpp"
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
struct Pilot {
    int backing = 0, slow = 0, elapsed = 0;
    bool gotPickup = false;
    Controls decide(const Match& match) {
        auto& p = match.drivers.front();
        Controls u;
        if (match.target < 0 || !p.vitals.alive())
            return u;
        auto delta = match.drivers[match.target].position - p.position;
        gotPickup |= match.collected;
        // Head for the Rain pickup across the road before pursuing opponents.
        bool collecting = !gotPickup && elapsed++ < 720;
        if (collecting)
            delta = match.pickups.items().at(31).position - p.position;
        float gap = glm::length(delta);
        float align = glm::dot(p.forward(), delta) / std::max(1.f, gap);
        float side = glm::dot(glm::cross(p.forward(), vec3(0, 1, 0)), delta);
        u.primary = !collecting;
        u.lookBack = align < -.7f;
        u.secondary = !collecting && std::abs(align) > .85f && gap < 4000 &&
                      (!u.lookBack || p.inventory.selected != Napalm);
        if (match.combat.active(0, p.inventory.selected)) {
            u.secondary = false;
            for (const auto& shot : match.combat.shots)
                if (!shot.owner && shot.detonable() && shot.age >= 12)
                    u.secondary = true;
        } else if (p.inventory.cooldown > 1 || p.triggerHeld)
            u.secondary = false;
        u.steer = std::abs(side) > 35 ? (side > 0 ? 16 : -16) : 0;
        if (backing > 0) {
            u.reverse = 15;
            u.steer = -u.steer;
            --backing;
        } else {
            if (std::abs(p.speed) < 100)
                slow++;
            else
                slow = 0;
            if (slow > 60) {
                backing = 60;
                slow = 0;
            }
            // Ease off in a tight turn to avoid orbiting a slower opponent.
            u.brake = align < .5f && p.speed > 800;
            u.throttle = u.brake ? 0 : 15;
            u.turbo = !collecting && gap > 2000 && align > .9f;
        }
        return u;
    }
};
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
    return pad.read(keys);
}
void replay(Scene& scene, SDL_Joystick* stick, Renderer* renderer) {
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
    for (auto expected : {Outcome::Victory, Outcome::Defeat}) {
        Pilot pilot;
        int pickups = 0, damage = 0, seconds = 0, respawns = 0;
        for (int frame = 0; frame < 60 * 300 && match.outcome == Outcome::Playing; ++frame) {
            auto input = expected == Outcome::Victory ? pilot.decide(match) : Controls{};
            if (expected == Outcome::Defeat) {
                // Move out of the spawn, then stay exposed without returning fire.
                input.throttle = frame < 120 ? 15 : 0;
                input.brake = frame > 120;
            }
            int before = match.drivers.front().vitals.health;
            auto actual = read(pad, stick, input);
            expect(actual.steer == input.steer && actual.throttle == input.throttle &&
                       actual.reverse == input.reverse && actual.lookBack == input.lookBack &&
                       actual.brake == input.brake && actual.turbo == input.turbo &&
                       actual.primary == input.primary && actual.secondary == input.secondary,
                   "input mismatch");
            match.step(scene, actual);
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
                  << (match.outcome == Outcome::Victory  ? "victory"
                      : match.outcome == Outcome::Defeat ? "defeat"
                                                         : "timeout")
                  << " after " << seconds << "s, " << damage << " damage, " << pickups << " pickups, "
                  << respawns << " respawns\n";
        expect(match.outcome == expected && damage > 0, "round outcome");
        if (expected == Outcome::Victory)
            expect(pickups > 0 && match.opponents() == 0, "pickup and elimination");
        else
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
        match.restart(scene);
        camera.reset();
        camera.update(scene, match.drivers.front(), false);
        render();
        expect(match.outcome == Outcome::Playing && match.opponents() == 2 &&
                   match.drivers[0].vitals.reserves == 2 && match.combat.shots.empty() &&
                   match.combat.debris.empty() && match.messages.lines().empty(),
               "clean restart");
        if (expected == Outcome::Defeat) {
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
        replay(s, nullptr, render ? &*renderer : nullptr);
        SDL_VirtualJoystickDesc desc;
        SDL_INIT_INTERFACE(&desc);
        desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
        desc.name = "TM3 replay";
        desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
        desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
        auto id = SDL_AttachVirtualJoystick(&desc);
        auto stick = SDL_OpenJoystick(id);
        expect(stick, "virtual gamepad");
        replay(s, stick, render ? &*renderer : nullptr);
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
