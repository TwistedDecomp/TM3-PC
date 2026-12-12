#pragma once
#include <glm/glm.hpp>

namespace tm3 {
struct Camera;
struct Stereo {
    float left = 0, right = 0;
};

struct Listener {
    glm::ivec3 eye{}, right{}, forward{};
    explicit Listener(const Camera&);
    Stereo gains(glm::ivec3 offset, int distance, int volume) const;
};

int dopplerPitch(int pitch, glm::ivec3 offset, glm::ivec3 sourceStep, glm::ivec3 listenerStep);
} // namespace tm3
