#include "input/rumble.hpp"
#include "game/battle/impact.hpp"
#include "game/battle/match.hpp"
#include "test.hpp"

using namespace tm3;
void testRumble() {
    RumblePresets patterns{};
    patterns[1] = {1, 3, 100, 60, 1};
    patterns[2] = {2, 2, 250, 250, 3};
    patterns[3] = {0, 2, 50, 70, 1};
    Rumble mixer;
    auto play = [&](uint8_t id) { return mixer.update(patterns, {&id, 1}); };
    auto next = [&] { return mixer.update(patterns, {}); };
    expect(play(1) == Motors{25700, 65535} && next() == Motors{25700, 65535},
           "motor pulse holds for one battle tick");
    expect(next() == Motors{86 * 257, 0}, "signed Q12 ramp truncates the step before interpolation");
    expect(play(2) == Motors{86 * 257, 65535}, "small motor restarts despite large motor priority");
    expect(next() == Motors{73 * 257, 65535} && next() == Motors{73 * 257, 65535} &&
               next() == Motors{0, 65535} && next() == Motors{},
           "motors stop independently");
    expect(play(2).low == 250 * 257 && play(1).low == 100 * 257 && play(3).low == 50 * 257 &&
               next().low == 50 * 257 && next().low == 60 * 257,
           "expired, weaker and equal priority ramps can be replaced");

    Driver player;
    for (int impulse : {200, 400, 1100, 2100, 2700, 3300, 4000})
        player.impulseFeedback({0, 0, -impulse});
    expect(player.rumbleRequests == std::vector<uint8_t>{1, 2, 3, 4, 5, 6, 1},
           "six recoil bands and above-range fallback");
    Scene s;
    s.models.front().name = "WARTHOG";
    s.models.front().extent = {60, 120, 100};
    s.spawns.push_back({{0, 0, 0}, {0, 0, -1}});
    s.collision.push_back(
        {{0, 1, 0}, {{{-2000, 0, 2000}, {2000, 0, 2000}, {2000, 0, -2000}, {-2000, 0, -2000}}}, 4});
    Match match(s);
    auto pulses = [&] { return match.drivers.front().rumbleRequests; };
    match.step(s, {.primary = true, .secondary = true});
    expect(pulses() == std::vector<uint8_t>{0, 1, 1, 1, 35},
           "gun and individual recoil events precede special");
    match.step(s, {});
    expect(pulses().empty(), "motor requests last one step");
    match.restart(s);
    match.step(s, {.jump = true});
    expect(pulses() == std::vector<uint8_t>{19}, "successful jump preset");
    match.restart(s);
    match.step(s, {.throttle = 15, .turbo = true});
    expect(pulses() == std::vector<uint8_t>{20}, "turbo preset");
    match.restart(s);
    auto& d = match.drivers.front();
    d.inventory.selected = Power;
    d.inventory.ammo[Power] = 1;
    match.step(s, {.lookBack = true, .secondary = true});
    expect(pulses().empty(), "rear missile skips recoil feedback");

    s.models.resize(2);
    Driver cpu;
    cpu.model = 1;
    cpu.position = {85, 0, 0};
    cpu.velocity = {-3000, 0, 0};
    cpu.frameOrigin = {185, 0, 0};
    player = {};
    std::vector<SoundEvent> crash;
    expect(resolveImpact(s, player, cpu, false, {}, &crash) &&
               player.rumbleRequests == std::vector<uint8_t>{9} && cpu.rumbleRequests.empty(),
           "ram feedback uses closing travel and only reaches the player");
    // The normalized axis is -4112. Shift the signed product before taking its magnitude.
    expect(crash.size() == 1 && crash.front().sample == 29 && crash.front().volume == 808 &&
               crash.front().position == vec3(42, 0, 0),
           "ram sound uses midpoint and relative travel");
}
