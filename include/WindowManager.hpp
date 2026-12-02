#pragma once

#include <SDL2/SDL.h>
#include <GLES2/gl2.h>
#include <string>

namespace bitcompass {

class WindowManager {
public:
    WindowManager(int width, int height, const std::string& title);
    ~WindowManager();

    WindowManager(const WindowManager&) = delete;
    WindowManager& operator=(const WindowManager&) = delete;

    WindowManager(WindowManager&& other) noexcept;
    WindowManager& operator=(WindowManager&& other) noexcept;

    bool init();
    void shutdown();

    void beginFrame(float r = 0.08f, float g = 0.09f, float b = 0.12f, float a = 1.0f) const;
    void endFrame() const;

    bool isValid() const noexcept { return window_ != nullptr && gl_context_ != nullptr; }
    int width() const noexcept { return width_; }
    int height() const noexcept { return height_; }
    SDL_Window* sdlWindow() const noexcept { return window_; }
    SDL_GLContext glContext() const noexcept { return gl_context_; }

private:
    void applyWindowIcon();

    int width_;
    int height_;
    std::string title_;
    SDL_Window* window_ = nullptr;
    SDL_GLContext gl_context_ = nullptr;
};

}  // namespace bitcompass