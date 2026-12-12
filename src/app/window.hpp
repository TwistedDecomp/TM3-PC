#pragma once
#include <SDL3/SDL.h>
#include <memory>
#include <stdexcept>

namespace tm3 {
class Window {
  public:
    std::unique_ptr<SDL_Window, decltype(&SDL_DestroyWindow)> handle{nullptr, SDL_DestroyWindow};
    SDL_GLContext context{};
    explicit Window(bool hidden) {
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 24);
        handle.reset(SDL_CreateWindow("TM3-PC", 1280, 720,
                                      SDL_WINDOW_OPENGL | SDL_WINDOW_RESIZABLE |
                                          SDL_WINDOW_HIGH_PIXEL_DENSITY |
                                          (hidden ? SDL_WINDOW_HIDDEN : 0)));
        if (!handle)
            throw std::runtime_error(SDL_GetError());
        context = SDL_GL_CreateContext(handle.get());
        if (!context)
            throw std::runtime_error(SDL_GetError());
        SDL_GL_SetSwapInterval(hidden ? 0 : 1);
    }
    ~Window() { SDL_GL_DestroyContext(context); }
};

} // namespace tm3
