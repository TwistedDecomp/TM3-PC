#include "audio/spatial.hpp"
#include "game/battle/fixed.hpp"
#include "game/camera.hpp"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace tm3 {
namespace {
int project(glm::ivec3 a, glm::ivec3 b) { return (a.x * b.x + a.y * b.y + a.z * b.z) >> 12; }
} // namespace

Listener::Listener(const Camera& camera) {
    eye = consoleVector(camera.eye);
    forward = consoleVector(camera.forward * 4096.f);
    right = consoleVector(glm::normalize(glm::cross(camera.forward, camera.up)) * 4096.f);
}

Stereo Listener::gains(glm::ivec3 offset, int distance, int volume) const {
    // calculateSpatialVolume has two slopes, continuous at 1023 units.
    int far = distance - 1023;
    int loss = far > 0 ? 8184 + far + far / 2 : distance * 8;
    int level = std::max(0, 0x5fff - loss);
    volume &= 0xffff;
    if (volume)
        level = std::min(0x5fff, level * volume / 256);
    int x = project(offset, right), z = project(offset, forward);
    int depth = std::abs(z) / 8;
    int angle = x ? int(std::round(std::atan2(double(x), double(depth)) * 2048 / std::numbers::pi)) : 0;
    int left = level * (1024 - angle) / 2048;
    int rightLevel = level * (1024 + angle) / 2048;
    // Rear sounds reverse the phase of the louder channel.
    if (z < 0) {
        if (left > rightLevel)
            left = -left;
        else
            rightLevel = -rightLevel;
    }
    // Default soundVolume is 8 of 16, with 0x4000 as unity SPU gain.
    return {float(left / 2) / 16384, float(rightLevel / 2) / 16384};
}

int dopplerPitch(int pitch, glm::ivec3 offset, glm::ivec3 sourceStep, glm::ivec3 listenerStep) {
    // doppler_pitch.c measures travel over a full 30 Hz step.
    auto axis = normalizeQ12(offset);
    int denominator = 0x222 + project(sourceStep, axis);
    if (!denominator)
        return pitch;
    int ratio = ((0x222 + project(listenerStep, axis)) * 4096) / denominator;
    if (ratio < 0 || ratio > 8192)
        return pitch;
    return roundQ12(pitch * ratio);
}
} // namespace tm3
