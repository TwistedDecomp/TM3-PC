#include "game/suspension.hpp"
#include <algorithm>
#include <cmath>

namespace tm3 {
namespace {
// Q12 coefficients from initializeVehiclePhysics, indexed by TER surface kind.
constexpr int front[] = {0x7c00, 0x7c00, 0x3000, 0x3000, 0x3000, 0x3000, 0x1800, 0, 0x3000};
constexpr int rear[] = {0x7800, 0x7800, 0x3000, 0x3000, 0x3000, 0x3000, 0x1800, 0, 0x3000};
constexpr int sliding[] = {0x2000, 0x2000, 0x1800, 0x1800, 0x1800, 0x1800, 0x800, 0, 0x1800};
constexpr float travel = 12;
constexpr vec3 vertical{0, 1, 0};
} // namespace

void Suspension::solve(const Scene& scene, const DriveSettings& car, vec3 heading, vec3& position,
                       vec3& velocity, vec3& up, float dt) {
    auto right = glm::normalize(glm::cross(heading, up));
    auto ahead = glm::cross(up, right);
    vec3 sum{};
    std::array<float, 4> height{};
    float error = 0, peak = 0;
    grounded = 0;
    supported.fill(false);
    spriteMaterial.fill(-1);
    grip = slidingGrip = drag = 0;
    fatal = false;
    for (int i = 0; i < 4; i++) {
        auto corner = position + right * (i % 2 ? car.halfTrack : -car.halfTrack) +
                      ahead * (i < 2 ? car.halfLength : -car.halfLength);
        // Include the distance travelled since the last tick on fast landings.
        float reach = std::max(64.f, -velocity.y * dt + 2);
        auto a = corner + vertical * reach;
        auto b = corner - vertical * travel;
        auto hit = trace(scene, a, b, Trace::Road);
        height[i] = -travel;
        if (!hit.found)
            continue;
        float compression = glm::mix(a.y, b.y, hit.fraction) - corner.y;
        float rising = glm::dot(velocity, hit.normal);
        if (compression < 0 && rising > 100)
            continue;
        height[i] = compression;
        peak = std::max(peak, compression);
        error += compression;
        supported[i] = true;
        ++grounded;
        sum += hit.normal;
        auto kind = hit.surface;
        if (hit.material < scene.wheelSprites.size() && !scene.wheelSprites[hit.material].frames.empty())
            spriteMaterial[i] = hit.material;
        fatal |= kind == 7;
        grip += (i < 2 ? front[kind] : rear[kind]) / (4 * 4096.f);
        slidingGrip += sliding[kind] / (4 * 4096.f);
        if (kind == 3 || kind == 4)
            drag += 0x30 / (4.f * car.wheelMass);
    }
    float correction = 0;
    if (grounded) {
        normal = glm::normalize(sum);
        // Reduced chassis model. Resolve the average vertical spring with
        // the original 8x extension and 0x400 Q12 damping. Keep tangential
        // momentum when leaving ramps instead of snapping to lower faces.
        float rate = glm::dot(velocity, normal) / normal.y;
        float force = 8 * error / grounded - 0.25f * rate;
        velocity.y += force * (4096.f / car.bodyMass) * dt;
        correction = std::max(0.f, peak - travel);
        position.y += correction;
        if (correction > 0)
            velocity -= normal * std::min(0.f, glm::dot(velocity, normal));
        up = glm::normalize(glm::mix(up, normal, 0.25f));
    } else {
        up = glm::normalize(glm::mix(up, vertical, 0.025f));
    }
    for (int i = 0; i < 4; i++)
        offset[i] = std::clamp(height[i] - correction, -travel, travel);
}
} // namespace tm3
