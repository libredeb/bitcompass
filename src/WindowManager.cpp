#include "WindowManager.hpp"
#include "Config.hpp"

#include <EGL/egl.h>
#include <SDL2/SDL_image.h>

#include <array>
#include <iostream>
#include <string>
#include <utility>
#include <unistd.h>

namespace bitcompass {

WindowManager::WindowManager(int width, int height, const std::string& title)
    : width_(width), height_(height), title_(title) {}

WindowManager::~WindowManager() {
    shutdown();
}

WindowManager::WindowManager(WindowManager&& other) noexcept
    : width_(other.width_),
      height_(other.height_),
      title_(std::move(other.title_)),
      window_(other.window_),
      gl_context_(other.gl_context_) {
    other.window_ = nullptr;
    other.gl_context_ = nullptr;
}

WindowManager& WindowManager::operator=(WindowManager&& other) noexcept {
    if (this != &other) {
        shutdown();
        width_ = other.width_;
        height_ = other.height_;
        title_ = std::move(other.title_);
        window_ = other.window_;
        gl_context_ = other.gl_context_;
        other.window_ = nullptr;
        other.gl_context_ = nullptr;
    }
    return *this;
}

bool WindowManager::init() {
    // Force a real EGL GLES driver. Without this, on X11 SDL often creates a
    // desktop-GL/GLX "ES profile" where eglGetCurrentDisplay() is nil — then
    // WPE-FDO initializes a *different* EGLDisplay and exported EGLImages
    // cannot bind into our GL texture (black web viewport, UI still draws).
    SDL_SetHint(SDL_HINT_OPENGL_ES_DRIVER, "1");

    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_JOYSTICK) != 0) {
        std::cerr << "[WindowManager] SDL_Init failed: " << SDL_GetError() << "\n";
        return false;
    }

    const char* driver = SDL_GetCurrentVideoDriver();
    std::cout << "[WindowManager] SDL Video Driver: "
              << (driver ? driver : "not yet initialized") << "\n";

    // Request OpenGL ES 2.0 context for HyperPixel / Mesa VC4/V3D compatibility
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_ES);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, kGlesMajorVersion);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, kGlesMinorVersion);
    SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
    SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
    SDL_GL_SetAttribute(SDL_GL_STENCIL_SIZE, 0);

    Uint32 window_flags =
        SDL_WINDOW_OPENGL | SDL_WINDOW_FULLSCREEN_DESKTOP | SDL_WINDOW_SHOWN;
    window_ = SDL_CreateWindow(
        title_.c_str(),
        SDL_WINDOWPOS_CENTERED,
        SDL_WINDOWPOS_CENTERED,
        width_,
        height_,
        window_flags);

    if (!window_) {
        std::cerr << "[WindowManager] SDL_CreateWindow failed: " << SDL_GetError() << "\n";
        shutdown();
        return false;
    }

    applyWindowIcon();

    // Sync width_/height_ with actual drawable pixel dimensions if fullscreen desktop differs
    int drawable_w = 0;
    int drawable_h = 0;
    SDL_GL_GetDrawableSize(window_, &drawable_w, &drawable_h);
    if (drawable_w > 0 && drawable_h > 0) {
        width_ = drawable_w;
        height_ = drawable_h;
    }

    gl_context_ = SDL_GL_CreateContext(window_);
    if (!gl_context_) {
        std::cerr << "[WindowManager] SDL_GL_CreateContext failed: " << SDL_GetError() << "\n";
        shutdown();
        return false;
    }

    // Only the virtual CursorRenderer pointer should be visible on GamerCard
    SDL_ShowCursor(SDL_DISABLE);

    if (SDL_GL_MakeCurrent(window_, gl_context_) != 0) {
        std::cerr << "[WindowManager] SDL_GL_MakeCurrent failed: " << SDL_GetError() << "\n";
        shutdown();
        return false;
    }

    // Enable swap interval (vsync) to avoid tearing on labwc / HyperPixel
    if (SDL_GL_SetSwapInterval(1) != 0) {
        std::cerr << "[WindowManager] Warning: could not enable vsync: " << SDL_GetError() << "\n";
    }

    const GLubyte* renderer = glGetString(GL_RENDERER);
    const GLubyte* gl_ver = glGetString(GL_VERSION);
    const EGLDisplay cur_egl = eglGetCurrentDisplay();
    std::cout << "[WindowManager] Active Video Driver: "
              << (SDL_GetCurrentVideoDriver() ? SDL_GetCurrentVideoDriver() : "unknown") << "\n";
    std::cout << "[WindowManager] Drawable Size: " << width_ << "x" << height_ << "\n";
    std::cout << "[WindowManager] GL_RENDERER: "
              << (renderer ? reinterpret_cast<const char*>(renderer) : "unknown") << "\n";
    std::cout << "[WindowManager] GL_VERSION: "
              << (gl_ver ? reinterpret_cast<const char*>(gl_ver) : "unknown") << "\n";
    std::cout << "[WindowManager] EGLDisplay: "
              << (cur_egl != EGL_NO_DISPLAY ? "current (shared with GL)" : "NONE — WPE will use SHM")
              << "\n";

    glViewport(0, 0, width_, height_);
    return true;
}

void WindowManager::applyWindowIcon() {
    if (!window_) {
        return;
    }

    if ((IMG_Init(IMG_INIT_PNG) & IMG_INIT_PNG) == 0) {
        std::cerr << "[WindowManager] IMG_Init(PNG) failed: " << IMG_GetError() << "\n";
        return;
    }

    // Prefer paths next to the binary so running from build/ or ~/bitcompass both work
    // even when BITCOMPASS_ICON_PATH was baked for another machine.
    std::string exe_dir;
    {
        char self_path[4096];
        const ssize_t n = readlink("/proc/self/exe", self_path, sizeof(self_path) - 1);
        if (n > 0) {
            self_path[n] = '\0';
            exe_dir = self_path;
            const auto slash = exe_dir.find_last_of('/');
            if (slash != std::string::npos) {
                exe_dir.resize(slash);
            }
        }
    }

    const std::string beside_exe = exe_dir.empty() ? std::string() : exe_dir + "/bitcompass.png";
    const std::string data_from_exe =
        exe_dir.empty() ? std::string() : exe_dir + "/../data/icons/bitcompass.png";
    const std::string data_from_build =
        exe_dir.empty() ? std::string() : exe_dir + "/data/icons/bitcompass.png";

    std::array<const char*, 8> candidates = {
#ifdef BITCOMPASS_ICON_PATH
        BITCOMPASS_ICON_PATH,
#endif
        beside_exe.empty() ? nullptr : beside_exe.c_str(),
        data_from_exe.empty() ? nullptr : data_from_exe.c_str(),
        data_from_build.empty() ? nullptr : data_from_build.c_str(),
        kAppIconRelativePath,
        "data/icons/bitcompass.png",
        "../data/icons/bitcompass.png",
        "icons/bitcompass.png",
    };

    SDL_Surface* icon = nullptr;
    const char* used_path = nullptr;
    for (const char* path : candidates) {
        if (!path || !*path) {
            continue;
        }
        icon = IMG_Load(path);
        if (icon) {
            used_path = path;
            break;
        }
    }

    if (!icon) {
        std::cerr << "[WindowManager] Warning: could not load app icon "
                  << kAppIconRelativePath << ": " << IMG_GetError() << "\n";
        return;
    }

    SDL_SetWindowIcon(window_, icon);
    SDL_FreeSurface(icon);
    std::cout << "[WindowManager] Window icon: " << used_path << "\n";
}

void WindowManager::shutdown() {
    if (gl_context_) {
        SDL_GL_DeleteContext(gl_context_);
        gl_context_ = nullptr;
    }
    if (window_) {
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    IMG_Quit();
    if (SDL_WasInit(0) != 0) {
        SDL_Quit();
    }
}

void WindowManager::beginFrame(float r, float g, float b, float a) const {
    glViewport(0, 0, width_, height_);
    glClearColor(r, g, b, a);
    glClear(GL_COLOR_BUFFER_BIT);
}

void WindowManager::endFrame() const {
    if (window_) {
        SDL_GL_SwapWindow(window_);
    }
}

}  // namespace bitcompass