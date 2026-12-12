#include "audio/music.hpp"
#include <array>

namespace tm3 {
void Music::play(const Disc& disc, size_t world) {
    if (stream)
        SDL_ClearAudioStream(stream.get());
    file = std::ifstream{};
    // playCdTrackList maps the eight campaign worlds to physical tracks 2-9.
    // Use the menu track for the remaining worlds in the driving preview.
    auto it = disc.music.find(world < 8 ? int(world) + 2 : 10);
    if (it == disc.music.end())
        return;
    start = it->second.start;
    file.open(it->second.path, std::ios::binary | std::ios::ate);
    if (!file || file.tellg() <= start) {
        SDL_Log("Audio track unavailable: %s", it->second.path.string().c_str());
        file.close();
        return;
    }
    file.seekg(start);
    if (!stream) {
        SDL_AudioSpec spec{SDL_AUDIO_S16LE, 2, 44100};
        if (SDL_InitSubSystem(SDL_INIT_AUDIO))
            stream.reset(
                SDL_OpenAudioDeviceStream(SDL_AUDIO_DEVICE_DEFAULT_PLAYBACK, &spec, nullptr, nullptr));
        if (!stream) {
            SDL_Log("Continuing without music: %s", SDL_GetError());
            return;
        }
        SDL_SetAudioStreamGain(stream.get(), 0.35f);
        paused = true;
    }
    update(false);
}

void Music::update(bool pause) {
    if (!stream || !file.is_open())
        return;
    if (pause != paused) {
        if (pause)
            SDL_PauseAudioStreamDevice(stream.get());
        else
            SDL_ResumeAudioStreamDevice(stream.get());
        paused = pause;
    }
    if (paused || SDL_GetAudioStreamQueued(stream.get()) >= 44100)
        return;
    std::array<char, 32768> samples;
    file.read(samples.data(), samples.size());
    auto bytes = file.gcount();
    if (bytes > 0)
        SDL_PutAudioStreamData(stream.get(), samples.data(), int(bytes) & ~3);
    if (file.eof()) {
        file.clear();
        file.seekg(start);
    } else if (!file)
        file.close();
}

bool Music::playing() const { return stream && file.is_open() && !paused; }
} // namespace tm3
