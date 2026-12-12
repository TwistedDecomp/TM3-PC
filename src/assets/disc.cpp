#include "assets/disc.hpp"
#include <algorithm>
#include <cstring>
#include <iomanip>
#include <openssl/sha.h>
#include <sstream>
#include <stdexcept>

namespace fs = std::filesystem;
namespace tm3 {
namespace {
constexpr unsigned block = 2048;
constexpr unsigned maxFile = 4 * 1024 * 1024;

fs::path parseCue(const fs::path& cue, std::map<int, Disc::Track>& music) {
    std::ifstream in(cue);
    std::string line, name, keyword, type;
    fs::path data;
    int number = 0;
    while (std::getline(in, line)) {
        std::istringstream row(line);
        if (!(row >> keyword))
            continue;
        if (keyword == "FILE") {
            name.clear();
            row >> std::quoted(name);
            number = 0;
        } else if (keyword == "TRACK") {
            if (!(row >> number >> type))
                break;
            if (number == 1 && type == "MODE2/2352" && !name.empty())
                data = cue.parent_path() / name;
        } else if (keyword == "INDEX" && number >= 2 && number <= 10 && type == "AUDIO") {
            int index, m, sec, frame;
            char a, b;
            if (!(row >> index >> m >> a >> sec >> b >> frame) || index != 1 || a != ':' || b != ':' ||
                m < 0 || m > 99 || sec < 0 || sec >= 60 || frame < 0 || frame >= 75)
                continue;
            auto path = cue.parent_path() / name;
            if (path != data && !name.empty())
                music[number] = {path, ((m * 60LL + sec) * 75 + frame) * 2352};
        }
    }
    if (!data.empty())
        return data;
    throw std::runtime_error("Expected a CUE with Track 01 MODE2/2352, or pass its data BIN directly.");
}

uint32_t le32(const Bytes& data, size_t i) {
    return data.at(i) | data.at(i + 1) << 8 | data.at(i + 2) << 16 | uint32_t(data.at(i + 3)) << 24;
}

void verifyRevision(const Bytes& exe) {
    unsigned char hash[SHA256_DIGEST_LENGTH];
    SHA256(exe.data(), exe.size(), hash);
    std::ostringstream hex;
    for (auto byte : hash)
        hex << std::hex << std::setfill('0') << std::setw(2) << int(byte);
    if (hex.str() != "c3318fde2878ff86f91030f99a2c89119f35c538c90e2e0694460380fd04a29f")
        throw std::runtime_error(
            "SCUS_942.49 checksum mismatch. Use Twisted Metal III US Rev 1 (v1.1).");
}
} // namespace

Disc::Disc(fs::path path) {
    if (fs::is_directory(path)) {
        root = path;
    } else {
        auto ext = path.extension().string();
        if (ext == ".cue" || ext == ".CUE")
            path = parseCue(path, music);
        track.open(path, std::ios::binary);
        if (!track)
            throw std::runtime_error("Cannot open " + path.string());
        for (unsigned format : {2352u, 2048u}) {
            stride = format;
            skip = format == 2352 ? 24 : 0;
            auto pvd = readExtent({16, block});
            if (pvd[0] != 1 || std::memcmp(pvd.data() + 1, "CD001", 5))
                continue;
            index({le32(pvd, 158), le32(pvd, 166)}, "");
            break;
        }
        if (files.empty())
            throw std::runtime_error("No ISO 9660 volume. Use the data track, starting at sector 0.");
    }
    auto exe = read("SCUS_942.49");
    verifyRevision(exe);
    // Rev 1 controllerRumblePresets. The PS-X EXE payload starts after
    // the 2048-byte header at the load address stored in that header.
    size_t base = 2048 + (0x8007e86cu - le32(exe, 0x18));
    for (size_t i = 0; i < rumble.size(); ++i) {
        size_t p = base + 8 * i;
        rumble[i] = {exe.at(p), exe.at(p + 1), exe.at(p + 2), exe.at(p + 3), le32(exe, p + 4)};
    }
}

Bytes Disc::readExtent(Entry e) {
    if (e.size > maxFile)
        throw std::runtime_error("Invalid disc extent size");
    Bytes out(e.size);
    for (unsigned offset = 0; offset < e.size; offset += block) {
        track.seekg((uint64_t(e.lba) + offset / block) * stride + skip);
        if (!track.read(reinterpret_cast<char*>(out.data() + offset), std::min(block, e.size - offset)))
            throw std::runtime_error("Truncated disc image");
    }
    return out;
}

void Disc::index(Entry directory, const std::string& prefix) {
    auto data = readExtent(directory);
    for (size_t p = 0; p < data.size();) {
        unsigned length = data[p];
        if (!length) {
            p = (p / block + 1) * block;
            continue;
        }
        if (length < 34 || p + length > data.size() || 33u + data[p + 32] > length)
            throw std::runtime_error("Malformed ISO directory");
        std::string name(reinterpret_cast<const char*>(data.data() + p + 33), data[p + 32]);
        if (name.ends_with(";1"))
            name.resize(name.size() - 2);
        Entry file{le32(data, p + 2), le32(data, p + 10)};
        if (!(data[p + 25] & 2))
            files.emplace(prefix + name, file);
        else if (prefix.empty() && (name == "CARS" || name == "WORLDS"))
            index(file, name + "/");
        p += length;
    }
}

bool Disc::contains(const std::string& name) const {
    return root.empty() ? files.contains(name) : fs::is_regular_file(root / name);
}

Bytes Disc::read(const std::string& name) {
    if (root.empty()) {
        if (auto it = files.find(name); it != files.end())
            return readExtent(it->second);
    } else {
        std::ifstream in(root / name, std::ios::ate | std::ios::binary);
        if (in && in.tellg() >= 0 && in.tellg() <= maxFile) {
            Bytes data(static_cast<size_t>(in.tellg()));
            in.seekg(0);
            if (in.read(reinterpret_cast<char*>(data.data()), data.size()))
                return data;
        }
    }
    throw std::runtime_error("Missing or unreadable game file: " + name);
}
} // namespace tm3
