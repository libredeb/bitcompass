#pragma once

#include <GLES2/gl2.h>
#include <glib.h>
#include <wpe/webkit.h>
#include <wpe/fdo.h>
#include <wpe/fdo-egl.h>

#include <cstdint>
#include <string>
#include <vector>

namespace bitcompass {

class WebEngine {
public:
    WebEngine(int viewport_width, int viewport_height, double zoom_level);
    ~WebEngine();

    WebEngine(const WebEngine&) = delete;
    WebEngine& operator=(const WebEngine&) = delete;

    bool init(const std::string& initial_url, const std::string& user_agent);
    void shutdown();

    // Pump GLib main context events without blocking the SDL2 render loop
    void pollEvents();

    // Navigation & view controls
    void loadUrl(const std::string& url);
    void loadStartPage();
    void reload();
    // Returns true when a back navigation was actually issued.
    bool goBack();
    void setZoomLevel(double zoom);
    double zoomLevel() const noexcept { return zoom_level_; }
    void setViewportSize(int width, int height);

    // OpenGL ES 2.0 texture holding the latest rendered web frame
    GLuint textureId() const noexcept { return gl_texture_; }
    int textureWidth() const noexcept { return tex_width_; }
    int textureHeight() const noexcept { return tex_height_; }
    bool hasFrame() const noexcept { return frame_ready_ && gl_texture_ != 0; }

    const std::string& currentUrl() const noexcept { return current_url_; }
    bool isLoading() const noexcept { return is_loading_; }
    bool isWebViewActive() const noexcept { return initialized_ && web_view_ != nullptr; }
    std::size_t blockedCount() const noexcept { return blocked_count_; }
    // True while a page editable (input/textarea/contenteditable) holds focus.
    bool isTextInputFocused() const noexcept { return text_input_focused_; }
    // True if the most recent page click landed on an editable (not sticky autofocus).
    bool consumeEditableClickHit() noexcept;
    // Drop an unconsumed hit-test before issuing a new page click.
    void clearEditableClickHit() noexcept;
    // After sendPointerClick, drain GLib until the page reports editable/non-editable
    // or timeout_ms elapses. Returns true only for an editable hit from that wait.
    bool awaitEditableClickHit(int timeout_ms);

    // Phase 5 input injection into WPE view backend
    void sendPointerMove(int x, int y);
    void sendPointerClick(int x, int y, bool pressed);
    void sendScroll(int x, int y, int delta_x, int delta_y);
    void sendKeyCharacter(const std::string& text);
    void sendKeyBackspace();
    void sendKeyClear();
    void sendKeyEnter();

private:
    using GlEglImageTargetTexture2DOES = void (*)(GLenum target, void* image);

    WebKitWebContext* createLowMemoryContext();
    void applyMemoryOptimizations(WebKitWebContext* context, WebKitSettings* settings);
    void installDarkColorSchemePreference(WebKitUserContentManager* manager);
    void installEditableFocusBridge(WebKitUserContentManager* manager);
    bool ensureGlTexture(int width, int height);
    void releaseGlTexture();
    void releaseLastEglImage();
    void bindEglImageToTexture(void* egl_image, int width, int height);
    void uploadPixelsToGlTexture(const uint8_t* bgra_data, int width, int height, int stride);
    void dispatchKeySym(
        uint32_t keysym,
        uint32_t hardware_keycode,
        bool pressed,
        uint32_t extra_modifiers = 0);
    bool isBlockedUri(const std::string& uri) const;
#if defined(BITCOMPASS_WPE_API_2)
    static void onScriptMessageEditable(
        WebKitUserContentManager* manager,
        JSCValue* value,
        gpointer user_data);
#else
    static void onScriptMessageEditable(
        WebKitUserContentManager* manager,
        WebKitJavascriptResult* js_result,
        gpointer user_data);
#endif

    // Called by WebKitWebViewBackend when the WebView is finalized (ownership transfer)
    static void destroyExportableFdo(void* data);

    static void onExportEglImage(void* data, EGLImageKHR image);
    static void onExportFdoEglImage(void* data, struct wpe_fdo_egl_exported_image* image);
    static void onExportedShmBuffer(void* data, struct wpe_fdo_shm_exported_buffer* buffer);
    static void onLoadChanged(WebKitWebView* web_view, WebKitLoadEvent load_event, gpointer user_data);
    static gboolean onDecidePolicy(
        WebKitWebView* web_view,
        WebKitPolicyDecision* decision,
        WebKitPolicyDecisionType decision_type,
        gpointer user_data);

    int viewport_width_;
    int viewport_height_;
    double zoom_level_;

    GMainContext* main_context_ = nullptr;
    GMainLoop* main_loop_ = nullptr;

    struct wpe_view_backend_exportable_fdo* exportable_fdo_ = nullptr;
    struct wpe_view_backend* view_backend_ = nullptr;
    // Once true, WebKit owns exportable_fdo_ via GDestroyNotify — do NOT destroy again
    bool exportable_owned_by_webkit_ = false;
    // true = classic SHM exportable (no dmabuf / no shared EGLDisplay)
    bool shm_backend_ = false;

    // Keep last EGL-exported image alive while the GL texture references it
    struct wpe_fdo_egl_exported_image* last_exported_image_ = nullptr;
    GlEglImageTargetTexture2DOES gl_egl_image_target_texture_2d_ = nullptr;

    WebKitWebContext* web_context_ = nullptr;
#if defined(BITCOMPASS_WPE_API_2)
    WebKitNetworkSession* network_session_ = nullptr;
#endif
    WebKitWebView* web_view_ = nullptr;
    GLuint gl_texture_ = 0;
    int tex_width_ = 0;
    int tex_height_ = 0;
    bool frame_ready_ = false;
    std::vector<uint8_t> staging_rgba_;

    int pointer_x_ = 0;
    int pointer_y_ = 0;
    uint32_t pointer_modifiers_ = 0;

    std::string current_url_;
    bool is_loading_ = false;
    bool initialized_ = false;
    bool text_input_focused_ = false;
    bool last_click_hit_editable_ = false;
    bool last_click_hit_resolved_ = false;
    std::size_t blocked_count_ = 0;
};

}  // namespace bitcompass
