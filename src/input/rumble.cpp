#include "input/rumble.hpp"

namespace tm3 {
Motors Rumble::update(const RumblePresets& presets, std::span<const uint8_t> requests) {
    // applyControllerPreset pulses the small motor even if a higher-priority
    // ramp already owns the large one. Equal priorities can replace a ramp.
    for (auto id : requests) {
        const auto& p = presets.at(id);
        if (p.hold)
            smallRemaining = 2 * p.hold;
        if (!p.duration || p.priority > priority)
            continue;
        priority = p.priority;
        largeRemaining = 2 * p.duration;
        initial = p.initial;
        step = (p.target - initial) * 4096 / p.duration;
        age = 0;
    }
    Motors out;
    if (smallRemaining) {
        out.high = 65535;
        --smallRemaining;
    }
    if (largeRemaining) {
        // controller_packet_decode.c uses a signed Q12 step per battle tick.
        int strength = initial + ((step * (age / 2)) >> 12);
        out.low = uint16_t(strength * 257);
        ++age;
        if (!--largeRemaining)
            priority = 255;
    }
    return out;
}
} // namespace tm3
