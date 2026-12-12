#pragma once
#include "assets/rumble.hpp"
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <map>
#include <string>
#include <vector>

namespace tm3 {
using Bytes = std::vector<uint8_t>;

// Reads 2048-byte logical blocks in place. Only fixed game paths are requested.
class Disc {
  public:
    explicit Disc(std::filesystem::path path);
    struct Track {
        std::filesystem::path path;
        std::streamoff start = 0;
    };
    std::map<int, Track> music;
    RumblePresets rumble{};
    bool contains(const std::string& name) const;
    Bytes read(const std::string& name);

  private:
    struct Entry {
        uint32_t lba, size;
    };
    std::filesystem::path root;
    std::ifstream track;
    unsigned stride = 2048, skip = 0;
    std::map<std::string, Entry> files;
    Bytes readExtent(Entry entry);
    void index(Entry directory, const std::string& prefix);
};
} // namespace tm3
