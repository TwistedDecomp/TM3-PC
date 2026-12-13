#include "assets/vab.hpp"
#include "assets/reader.hpp"
#include <algorithm>

namespace tm3 {
Sample decodeSample(const Bytes& bank, unsigned index) {
    File f{bank};
    require(f.u32(0) == 0x56414270, "Invalid VAB header");
    unsigned count = f.u16(22), programs = f.u16(18);
    require(programs <= 128 && count <= 255 && index < count, "Invalid VAB sample index");
    // uploadVabSamples: skip the 128 program headers and 16 tones per
    // active program. Lengths are stored in units of eight bytes.
    size_t table = 32 + 128 * 16 + programs * 512;
    size_t start = table + 512;
    for (unsigned i = 0; i < index; i++)
        start += 8 * f.u16(table + 2 + i * 2);
    size_t length = 8 * f.u16(table + 2 + index * 2);
    f.check(start, length);
    require(length && length % 16 == 0, "Invalid ADPCM sample size");
    constexpr int predictors[][2] = {{0, 0}, {60, 0}, {115, -52}, {98, -55}, {122, -60}};
    int last = 0, previous = 0;
    Sample sample;
    // uploadVabSamples indexes tones by sample, even beyond the active
    // programs in the two base banks. Small synthetic banks may end sooner.
    size_t note = 32 + 128 * 16 + index * 512 + 4;
    if (note < bank.size()) {
        auto center = f.u8(note);
        sample.pitch = center == 48 ? 0x3d5 : center == 60 ? 0x7aa : 0x51c;
    }
    for (size_t p = start; p < start + length; p += 16) {
        int filter = f.u8(p) >> 4, shift = f.u8(p) & 15, flags = f.u8(p + 1);
        require(filter < 5 && shift <= 12, "Invalid ADPCM block");
        if (flags & 4)
            sample.loop = sample.pcm.size();
        for (int i = 0; i < 28; i++) {
            int nibble = (f.u8(p + 2 + i / 2) >> (4 * (i % 2))) & 15;
            if (nibble >= 8)
                nibble -= 16;
            int prediction = (last * predictors[filter][0] + previous * predictors[filter][1] + 32) >> 6;
            previous = last;
            last = std::clamp(nibble * (4096 >> shift) + prediction, -32768, 32767);
            sample.pcm.push_back(int16_t(last));
        }
        // Some Rev 1 samples contain non-audio padding after the end flag.
        if (flags & 1) {
            if (!(flags & 2))
                sample.loop.reset();
            return sample;
        }
    }
    throw std::runtime_error("Missing ADPCM end flag");
}
} // namespace tm3
