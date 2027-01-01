#include "WebEngine.hpp"
#include "Config.hpp"
#include "StartPageHtml.hpp"

#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2ext.h>
#include <wayland-server-core.h>
#include <wpe/unstable/fdo-shm.h>
#include <xkbcommon/xkbcommon.h>
#include <algorithm>
#include <array>
#include <cmath>
#include <cctype>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace bitcompass {

namespace {

// Lightweight host blocklist — cut trackers/ads that inflate Wix and search pages.
constexpr std::array<const char*, 32> kBlockedHosts = {
    "doubleclick.net",
    "googlesyndication.com",
    "google-analytics.com",
    "googletagmanager.com",
    "googleadservices.com",
    "adservice.google.com",
    "pagead2.googlesyndication.com",
    "scorecardresearch.com",
    "quantserve.com",
    "taboola.com",
    "outbrain.com",
    "criteo.com",
    "facebook.net",
    "facebook.com",
    "connect.facebook.net",
    "segment.io",
    "hotjar.com",
    "clarity.ms",
    "static.parastorage.com",
    "frog.wix.com",
    "sentry.wixpress.com",
    "wix-code.com",
    "wixapps.net",
    "amazon-adsystem.com",
    "ads-twitter.com",
    "ads.linkedin.com",
    "moatads.com",
    "pubmatic.com",
    "openx.net",
    "adnxs.com",
    "rubiconproject.com",
    "casalemedia.com",
};

std::string toLowerAscii(std::string s) {
    for (char& c : s) {
        c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    }
    return s;
}

std::string extractHost(const std::string& uri) {
    const auto scheme_pos = uri.find("://");
    if (scheme_pos == std::string::npos) {
        return {};
    }
    const std::size_t host_start = scheme_pos + 3;
    const std::size_t host_end = uri.find_first_of("/?#:", host_start);
    const std::string host = (host_end == std::string::npos)
                                 ? uri.substr(host_start)
                                 : uri.substr(host_start, host_end - host_start);
    return toLowerAscii(host);
}

uint32_t getEventTimestampMs() {
    return static_cast<uint32_t>(g_get_monotonic_time() / 1000);
}

std::string normalizeUrl(const std::string& raw) {
    if (raw.empty()) {
        return kDefaultHomeUrl;
    }
    auto start = std::find_if_not(raw.begin(), raw.end(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    });
    auto end = std::find_if_not(raw.rbegin(), raw.rend(), [](unsigned char ch) {
        return std::isspace(ch) != 0;
    }).base();
    if (start >= end) {
        return kDefaultHomeUrl;
    }
    std::string trimmed(start, end);
    if (trimmed.find("://") == std::string::npos) {
        return "https://" + trimmed;
    }
    return trimmed;
}

bool eglDisplayHasDmaBufImport(EGLDisplay display) {
    if (display == EGL_NO_DISPLAY) {
        return false;
    }
    const char* exts = eglQueryString(display, EGL_EXTENSIONS);
    if (!exts) {
        return false;
    }
    // Without this, FDO's createImage(dmabuf) fails silently and export stalls.
    return std::strstr(exts, "EGL_EXT_image_dma_buf_import") != nullptr;
}

}  // namespace

WebEngine::WebEngine(int viewport_width, int viewport_height, double zoom_level)
    : viewport_width_(std::max(64, viewport_width)),
      viewport_height_(std::max(64, viewport_height)),
      zoom_level_(zoom_level > 0.1 ? zoom_level : kDefaultZoomLevel) {}

WebEngine::~WebEngine() {
    shutdown();
}

void WebEngine::destroyExportableFdo(void* data) {
    auto* exportable = static_cast<struct wpe_view_backend_exportable_fdo*>(data);
    if (exportable) {
        wpe_view_backend_exportable_fdo_destroy(exportable);
    }
}

WebKitWebContext* WebEngine::createLowMemoryContext() {
    // Must configure pressure BEFORE any network session / data manager exists (WebKit global).
    WebKitMemoryPressureSettings* pressure = webkit_memory_pressure_settings_new();
    webkit_memory_pressure_settings_set_memory_limit(pressure, kWebProcessMemoryLimitMiB);
    webkit_memory_pressure_settings_set_conservative_threshold(pressure, 0.33);
    webkit_memory_pressure_settings_set_strict_threshold(pressure, 0.50);
    webkit_memory_pressure_settings_set_kill_threshold(pressure, 0.0);
    webkit_memory_pressure_settings_set_poll_interval(pressure, 1.0);
#if defined(BITCOMPASS_WPE_API_2)
    webkit_network_session_set_memory_pressure_settings(pressure);
#else
    webkit_website_data_manager_set_memory_pressure_settings(pressure);
#endif
    webkit_memory_pressure_settings_free(pressure);

#if defined(BITCOMPASS_WPE_API_2)
    // API 2.0: ephemeral network session owns the WebsiteDataManager; pass it to WebView.
    network_session_ = webkit_network_session_new_ephemeral();
    if (!network_session_) {
        std::cerr << "[WebEngine] Failed to create ephemeral WebKitNetworkSession\n";
        return nullptr;
    }
    WebKitWebContext* context = webkit_web_context_new();
#else
    // Ephemeral manager: no on-disk HTTP/app caches — keeps RAM predictable on 512 MB.
    WebKitWebsiteDataManager* data_manager = webkit_website_data_manager_new_ephemeral();
    WebKitWebContext* context = webkit_web_context_new_with_website_data_manager(data_manager);
    g_object_unref(data_manager);
#endif

    if (!context) {
        std::cerr << "[WebEngine] Failed to create low-memory WebKitWebContext\n";
#if defined(BITCOMPASS_WPE_API_2)
        g_object_unref(network_session_);
        network_session_ = nullptr;
#endif
        return nullptr;
    }

    webkit_web_context_set_cache_model(context, WEBKIT_CACHE_MODEL_DOCUMENT_VIEWER);
    webkit_web_context_set_spell_checking_enabled(context, FALSE);
#if !defined(BITCOMPASS_WPE_API_2)
    webkit_web_context_set_favicon_database_directory(context, nullptr);

    // Single shared secondary process — mandatory for Pi Zero 2 W RAM budget.
    G_GNUC_BEGIN_IGNORE_DEPRECATIONS
    webkit_web_context_set_process_model(
        context,
        WEBKIT_PROCESS_MODEL_SHARED_SECONDARY_PROCESS);
    G_GNUC_END_IGNORE_DEPRECATIONS
#endif

    std::cout << "[WebEngine] Low-memory context: ephemeral cache, "
              << kWebProcessMemoryLimitMiB << " MiB pressure limit\n";
    return context;
}

void WebEngine::applyMemoryOptimizations(WebKitWebContext* context, WebKitSettings* settings) {
    if (context) {
        webkit_web_context_set_cache_model(context, WEBKIT_CACHE_MODEL_DOCUMENT_VIEWER);
#if defined(BITCOMPASS_WPE_API_2)
        if (network_session_) {
            WebKitWebsiteDataManager* manager =
                webkit_network_session_get_website_data_manager(network_session_);
            if (manager) {
                webkit_website_data_manager_clear(
                    manager,
                    WEBKIT_WEBSITE_DATA_MEMORY_CACHE,
                    0,
                    nullptr,
                    nullptr,
                    nullptr);
            }
        }
#else
        webkit_web_context_clear_cache(context);
#endif
    }

    if (settings) {
        webkit_settings_set_enable_page_cache(settings, FALSE);
        G_GNUC_BEGIN_IGNORE_DEPRECATIONS
        webkit_settings_set_enable_offline_web_application_cache(settings, FALSE);
        webkit_settings_set_enable_dns_prefetching(settings, FALSE);
        G_GNUC_END_IGNORE_DEPRECATIONS
        webkit_settings_set_enable_html5_database(settings, FALSE);
        webkit_settings_set_enable_html5_local_storage(settings, FALSE);
        // WebGL / media stacks are heavy on VC4/V3D + RAM — keep off for handheld.
        webkit_settings_set_enable_webgl(settings, FALSE);
        webkit_settings_set_enable_webaudio(settings, FALSE);
        webkit_settings_set_enable_media(settings, FALSE);
        webkit_settings_set_enable_media_capabilities(settings, FALSE);
        webkit_settings_set_enable_media_stream(settings, FALSE);
        webkit_settings_set_enable_mediasource(settings, FALSE);
        webkit_settings_set_enable_encrypted_media(settings, FALSE);
        webkit_settings_set_enable_webrtc(settings, FALSE);
        // Smooth scrolling helps absorb small continuous axis deltas from L/R.
        webkit_settings_set_enable_smooth_scrolling(settings, TRUE);
        (void)kMaxCacheModelBytes;
    }
}

bool WebEngine::consumeEditableClickHit() noexcept {
    const bool hit = last_click_hit_editable_;
    last_click_hit_editable_ = false;
    last_click_hit_resolved_ = false;
    return hit;
}

void WebEngine::clearEditableClickHit() noexcept {
    last_click_hit_editable_ = false;
    last_click_hit_resolved_ = false;
}

bool WebEngine::awaitEditableClickHit(int timeout_ms) {
    if (!initialized_ || !main_context_) {
        return false;
    }
    const int clamped_ms = std::max(1, std::min(timeout_ms, 100));
    const gint64 deadline =
        g_get_monotonic_time() + static_cast<gint64>(clamped_ms) * 1000;
    while (!last_click_hit_resolved_ && g_get_monotonic_time() < deadline) {
        pollEvents();
        if (last_click_hit_resolved_) {
            break;
        }
    }
    return consumeEditableClickHit();
}

void WebEngine::installDarkColorSchemePreference(WebKitUserContentManager* manager) {
    if (!manager || !kPreferDarkColorScheme) {
        return;
    }

    // Sites that honor CSS color-scheme / meta color-scheme will pick dark UI.
    // WPE 2.38 has no prefers-color-scheme setting, so this is the portable hook.
    WebKitUserStyleSheet* sheet = webkit_user_style_sheet_new(
        ":root, html { color-scheme: dark; }",
        WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_STYLE_LEVEL_USER,
        nullptr,
        nullptr);
    if (sheet) {
        webkit_user_content_manager_add_style_sheet(manager, sheet);
        webkit_user_style_sheet_unref(sheet);
    }

    WebKitUserScript* script = webkit_user_script_new(
        "(function(){"
        "try{"
        "var r=document.documentElement;"
        "r.style.colorScheme='dark';"
        "if(document.head){"
        "var m=document.querySelector('meta[name=\"color-scheme\"]');"
        "if(!m){m=document.createElement('meta');m.name='color-scheme';document.head.appendChild(m);}"
        "m.content='dark';"
        "}"
        "}catch(e){}"
        "})();",
        WEBKIT_USER_CONTENT_INJECT_ALL_FRAMES,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
        nullptr,
        nullptr);
    if (script) {
        webkit_user_content_manager_add_script(manager, script);
        webkit_user_script_unref(script);
    }

    std::cout << "[WebEngine] Dark color-scheme preference installed\n";
}

void WebEngine::onScriptMessageEditable(
    WebKitUserContentManager* /*manager*/,
#if defined(BITCOMPASS_WPE_API_2)
    JSCValue* value,
#else
    WebKitJavascriptResult* js_result,
#endif
    gpointer user_data) {
    auto* self = static_cast<WebEngine*>(user_data);
#if defined(BITCOMPASS_WPE_API_2)
    if (!self || !value) {
        return;
    }
#else
    if (!self || !js_result) {
        return;
    }

    JSCValue* value = webkit_javascript_result_get_js_value(js_result);
#endif
    if (!value || !jsc_value_is_string(value)) {
        return;
    }

    gchar* text = jsc_value_to_string(value);
    if (!text) {
        return;
    }
    if (std::strcmp(text, "focus") == 0) {
        self->text_input_focused_ = true;
    } else if (std::strcmp(text, "blur") == 0) {
        self->text_input_focused_ = false;
    } else if (std::strcmp(text, "editable-hit") == 0) {
        self->last_click_hit_editable_ = true;
        self->last_click_hit_resolved_ = true;
        self->text_input_focused_ = true;
    } else if (std::strcmp(text, "non-editable-hit") == 0) {
        self->last_click_hit_editable_ = false;
        self->last_click_hit_resolved_ = true;
        // Keep text_input_focused_ as-is: sites like DDG often leave the search
        // box focused after clicking a result; OSK open uses hit-test only.
    }
    g_free(text);
}

void WebEngine::installEditableFocusBridge(WebKitUserContentManager* manager) {
    if (!manager) {
        return;
    }

#if defined(BITCOMPASS_WPE_API_2)
    const gboolean registered =
        webkit_user_content_manager_register_script_message_handler(
            manager, "bitcompassEditable", nullptr);
#else
    const gboolean registered =
        webkit_user_content_manager_register_script_message_handler(
            manager, "bitcompassEditable");
#endif
    if (!registered) {
        std::cerr << "[WebEngine] Failed to register bitcompassEditable message handler\n";
        return;
    }

    g_signal_connect(
        manager,
        "script-message-received::bitcompassEditable",
        G_CALLBACK(&WebEngine::onScriptMessageEditable),
        this);

    // Focus tracking + click hit-test: OSK opens only when A lands on an editable,
    // so DuckDuckGo autofocus no longer opens the keyboard when clicking search links.
    // Use mousedown only: WPE synthesizes mouse button events, not Pointer Events, so a
    // PointerEvent-only listener never fires. Avoid a second click listener — a late
    // duplicate editable-hit would reopen the OSK on the next non-editable tap.
    WebKitUserScript* script = webkit_user_script_new(
        "(function(){"
        "function isEditable(el){"
        "if(!el||el.nodeType!==1)return false;"
        "var t=(el.tagName||'').toLowerCase();"
        "if(t==='textarea')return true;"
        "if(t==='input'){"
        "var ty=(el.type||'text').toLowerCase();"
        "return ['text','search','email','url','password','tel','number',''].indexOf(ty)>=0;"
        "}"
        "if(el.isContentEditable)return true;"
        "return false;"
        "}"
        "function hitEditable(el){"
        "for(var n=el;n&&n!==document;n=n.parentElement){"
        "if(isEditable(n))return true;"
        "if((n.tagName||'').toLowerCase()==='a')return false;"
        "}"
        "return false;"
        "}"
        "function post(s){"
        "try{"
        "if(window.webkit&&webkit.messageHandlers&&webkit.messageHandlers.bitcompassEditable){"
        "webkit.messageHandlers.bitcompassEditable.postMessage(s);"
        "}"
        "}catch(e){}"
        "}"
        "document.addEventListener('focusin',function(ev){"
        "if(isEditable(ev.target))post('focus');"
        "},true);"
        "document.addEventListener('focusout',function(ev){"
        "if(isEditable(ev.target)){"
        "setTimeout(function(){if(!isEditable(document.activeElement))post('blur');},0);"
        "}"
        "},true);"
        "document.addEventListener('mousedown',function(ev){"
        "if(typeof ev.button==='number'&&ev.button!==0)return;"
        "post(hitEditable(ev.target)?'editable-hit':'non-editable-hit');"
        "},true);"
        "})();",
        WEBKIT_USER_CONTENT_INJECT_TOP_FRAME,
        WEBKIT_USER_SCRIPT_INJECT_AT_DOCUMENT_START,
        nullptr,
        nullptr);
    if (script) {
        webkit_user_content_manager_add_script(manager, script);
        webkit_user_script_unref(script);
    }

    std::cout << "[WebEngine] Editable-focus OSK bridge installed\n";
}

bool WebEngine::isBlockedUri(const std::string& uri) const {
    if (uri.empty()) {
        return false;
    }
    const std::string lower = toLowerAscii(uri);
    if (lower.rfind("javascript:", 0) == 0 || lower.rfind("file:", 0) == 0) {
        return true;
    }
    const std::string host = extractHost(lower);
    if (host.empty()) {
        return false;
    }
    for (const char* blocked : kBlockedHosts) {
        const std::string b(blocked);
        if (host == b ||
            (host.size() > b.size() && host[host.size() - b.size() - 1] == '.' &&
             host.compare(host.size() - b.size(), b.size(), b) == 0)) {
            return true;
        }
    }
    return false;
}

bool WebEngine::ensureGlTexture(int width, int height) {
    if (width <= 0 || height <= 0) {
        return false;
    }
    if (gl_texture_ != 0 && tex_width_ == width && tex_height_ == height) {
        return true;
    }

    if (gl_texture_ == 0) {
        glGenTextures(1, &gl_texture_);
        if (gl_texture_ == 0) {
            return false;
        }
    }

    glBindTexture(GL_TEXTURE_2D, gl_texture_);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glBindTexture(GL_TEXTURE_2D, 0);

    tex_width_ = width;
    tex_height_ = height;
    return true;
}

void WebEngine::releaseLastEglImage() {
    if (last_exported_image_ && exportable_fdo_) {
        wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(
            exportable_fdo_,
            last_exported_image_);
    }
    last_exported_image_ = nullptr;
}

void WebEngine::releaseGlTexture() {
    releaseLastEglImage();
    if (gl_texture_ != 0) {
        glDeleteTextures(1, &gl_texture_);
        gl_texture_ = 0;
    }
    tex_width_ = 0;
    tex_height_ = 0;
    frame_ready_ = false;
    staging_rgba_.clear();
}

void WebEngine::bindEglImageToTexture(void* egl_image, int width, int height) {
    if (!egl_image || !gl_egl_image_target_texture_2d_ || width <= 0 || height <= 0) {
        return;
    }
    if (!ensureGlTexture(width, height)) {
        return;
    }

    glBindTexture(GL_TEXTURE_2D, gl_texture_);
    // Zero-copy: sampler2D reads the WPE/GBM buffer via EGLImage
    gl_egl_image_target_texture_2d_(GL_TEXTURE_2D, egl_image);
    glBindTexture(GL_TEXTURE_2D, 0);

    tex_width_ = width;
    tex_height_ = height;
    frame_ready_ = true;
}

void WebEngine::uploadPixelsToGlTexture(
    const uint8_t* bgra_data,
    int width,
    int height,
    int stride) {
    if (!bgra_data || width <= 0 || height <= 0 || stride < width * 4) {
        return;
    }

    const std::size_t rgba_bytes =
        static_cast<std::size_t>(width) * static_cast<std::size_t>(height) * 4;
    if (staging_rgba_.size() != rgba_bytes) {
        staging_rgba_.resize(rgba_bytes);
    }

    for (int y = 0; y < height; ++y) {
        const uint8_t* src_row =
            bgra_data + static_cast<std::size_t>(y) * static_cast<std::size_t>(stride);
        uint8_t* dst_row =
            staging_rgba_.data() + static_cast<std::size_t>(y) * static_cast<std::size_t>(width) * 4;
        for (int x = 0; x < width; ++x) {
            const uint8_t b = src_row[x * 4 + 0];
            const uint8_t g = src_row[x * 4 + 1];
            const uint8_t r = src_row[x * 4 + 2];
            const uint8_t a = src_row[x * 4 + 3];
            dst_row[x * 4 + 0] = r;
            dst_row[x * 4 + 1] = g;
            dst_row[x * 4 + 2] = b;
            dst_row[x * 4 + 3] = a;
        }
    }

    const bool need_alloc = (gl_texture_ == 0 || tex_width_ != width || tex_height_ != height);
    if (!ensureGlTexture(width, height)) {
        return;
    }

    glBindTexture(GL_TEXTURE_2D, gl_texture_);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    if (need_alloc) {
        glTexImage2D(
            GL_TEXTURE_2D,
            0,
            GL_RGBA,
            width,
            height,
            0,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            staging_rgba_.data());
    } else {
        glTexSubImage2D(
            GL_TEXTURE_2D,
            0,
            0,
            0,
            width,
            height,
            GL_RGBA,
            GL_UNSIGNED_BYTE,
            staging_rgba_.data());
    }
    glBindTexture(GL_TEXTURE_2D, 0);

    tex_width_ = width;
    tex_height_ = height;
    frame_ready_ = true;
}

void WebEngine::onExportEglImage(void* data, EGLImageKHR image) {
    auto* self = static_cast<WebEngine*>(data);
    if (!self || !self->exportable_fdo_) {
        return;
    }

    if (image) {
        const bool first = !self->frame_ready_;
        self->bindEglImageToTexture(image, self->viewport_width_, self->viewport_height_);
        if (first && self->frame_ready_) {
            std::cout << "[WebEngine] First frame via legacy EGLImage "
                      << self->viewport_width_ << "x" << self->viewport_height_ << "\n";
        }
        wpe_view_backend_exportable_fdo_egl_dispatch_release_image(self->exportable_fdo_, image);
    }

    wpe_view_backend_exportable_fdo_dispatch_frame_complete(self->exportable_fdo_);
}

void WebEngine::onExportFdoEglImage(void* data, struct wpe_fdo_egl_exported_image* image) {
    auto* self = static_cast<WebEngine*>(data);
    if (!self || !self->exportable_fdo_) {
        return;
    }

    if (image) {
        void* egl_image = wpe_fdo_egl_exported_image_get_egl_image(image);
        const int width = static_cast<int>(wpe_fdo_egl_exported_image_get_width(image));
        const int height = static_cast<int>(wpe_fdo_egl_exported_image_get_height(image));
        if (egl_image) {
            const bool first = !self->frame_ready_;
            self->bindEglImageToTexture(egl_image, width, height);
            if (first && self->frame_ready_) {
                std::cout << "[WebEngine] First frame via FDO EGLImage " << width << "x" << height
                          << "\n";
            }
        }

        if (self->last_exported_image_ && self->last_exported_image_ != image) {
            wpe_view_backend_exportable_fdo_egl_dispatch_release_exported_image(
                self->exportable_fdo_,
                self->last_exported_image_);
        }
        self->last_exported_image_ = image;
    }

    wpe_view_backend_exportable_fdo_dispatch_frame_complete(self->exportable_fdo_);
}

void WebEngine::onExportedShmBuffer(void* data, struct wpe_fdo_shm_exported_buffer* buffer) {
    auto* self = static_cast<WebEngine*>(data);
    if (!self || !self->exportable_fdo_) {
        return;
    }

    if (buffer) {
        struct wl_shm_buffer* shm_buf = wpe_fdo_shm_exported_buffer_get_shm_buffer(buffer);
        if (shm_buf) {
            const int32_t w = wl_shm_buffer_get_width(shm_buf);
            const int32_t h = wl_shm_buffer_get_height(shm_buf);
            const int32_t stride = wl_shm_buffer_get_stride(shm_buf);
            wl_shm_buffer_begin_access(shm_buf);
            const void* raw_data = wl_shm_buffer_get_data(shm_buf);
            if (raw_data && w > 0 && h > 0 && stride >= w * 4) {
                const bool first = !self->frame_ready_;
                self->uploadPixelsToGlTexture(static_cast<const uint8_t*>(raw_data), w, h, stride);
                if (first && self->frame_ready_) {
                    std::cout << "[WebEngine] First frame via SHM " << w << "x" << h << "\n";
                }
            }
            wl_shm_buffer_end_access(shm_buf);
        }

        if (self->shm_backend_) {
            wpe_view_backend_exportable_fdo_dispatch_release_shm_exported_buffer(
                self->exportable_fdo_,
                buffer);
        } else {
            wpe_view_backend_exportable_fdo_egl_dispatch_release_shm_exported_buffer(
                self->exportable_fdo_,
                buffer);
        }
    }

    wpe_view_backend_exportable_fdo_dispatch_frame_complete(self->exportable_fdo_);
}

void WebEngine::onLoadChanged(
    WebKitWebView* web_view,
    WebKitLoadEvent load_event,
    gpointer user_data) {
    auto* self = static_cast<WebEngine*>(user_data);
    if (!self || !web_view) {
        return;
    }

    const gchar* uri = webkit_web_view_get_uri(web_view);
    if (uri && *uri) {
        // load_html may briefly report about:blank; keep the stable internal home id.
        if (!(std::strcmp(uri, "about:blank") == 0 &&
              self->current_url_ == kHomeInternalUrl)) {
            self->current_url_ = uri;
        }
    }

    switch (load_event) {
        case WEBKIT_LOAD_STARTED:
        case WEBKIT_LOAD_REDIRECTED:
        case WEBKIT_LOAD_COMMITTED:
            self->is_loading_ = true;
            break;
        case WEBKIT_LOAD_FINISHED:
            self->is_loading_ = false;
            std::cout << "[WebEngine] Loaded: " << self->current_url_ << "\n";
            // Kick the drawing area again — some WPE builds won't create the
            // EGL target until size+activity are observed after first layout.
            if (self->view_backend_) {
                wpe_view_backend_dispatch_set_size(
                    self->view_backend_,
                    static_cast<uint32_t>(self->viewport_width_),
                    static_cast<uint32_t>(self->viewport_height_));
                wpe_view_backend_add_activity_state(
                    self->view_backend_,
                    wpe_view_activity_state_visible |
                        wpe_view_activity_state_focused |
                        wpe_view_activity_state_in_window);
            }
            if (self->exportable_fdo_) {
                wpe_view_backend_exportable_fdo_dispatch_frame_complete(self->exportable_fdo_);
            }
            break;
    }
}

gboolean WebEngine::onDecidePolicy(
    WebKitWebView* web_view,
    WebKitPolicyDecision* decision,
    WebKitPolicyDecisionType decision_type,
    gpointer user_data) {
    (void)web_view;
    auto* self = static_cast<WebEngine*>(user_data);

    if (!self || !decision) {
        return FALSE;
    }

    if (decision_type == WEBKIT_POLICY_DECISION_TYPE_NAVIGATION_ACTION ||
        decision_type == WEBKIT_POLICY_DECISION_TYPE_NEW_WINDOW_ACTION) {
        auto* nav_decision = WEBKIT_NAVIGATION_POLICY_DECISION(decision);
        WebKitNavigationAction* action =
            webkit_navigation_policy_decision_get_navigation_action(nav_decision);
        WebKitURIRequest* req = action ? webkit_navigation_action_get_request(action) : nullptr;
        const gchar* uri = req ? webkit_uri_request_get_uri(req) : nullptr;
        if (uri && self->isBlockedUri(uri)) {
            ++self->blocked_count_;
            std::cout << "[WebEngine] Blocked navigation: " << uri << "\n";
            webkit_policy_decision_ignore(decision);
            return TRUE;
        }
        webkit_policy_decision_use(decision);
        return TRUE;
    }

    if (decision_type == WEBKIT_POLICY_DECISION_TYPE_RESPONSE) {
        auto* resp_decision = WEBKIT_RESPONSE_POLICY_DECISION(decision);
        WebKitURIRequest* req = webkit_response_policy_decision_get_request(resp_decision);
        const gchar* uri = req ? webkit_uri_request_get_uri(req) : nullptr;
        if (uri && self->isBlockedUri(uri)) {
            ++self->blocked_count_;
            webkit_policy_decision_ignore(decision);
            return TRUE;
        }
        webkit_policy_decision_use(decision);
        return TRUE;
    }

    return FALSE;
}

bool WebEngine::init(const std::string& initial_url, const std::string& user_agent) {
    if (initialized_) {
        return true;
    }

    current_url_ = normalizeUrl(initial_url);
    main_context_ = g_main_context_ref(g_main_context_default());
    main_loop_ = g_main_loop_new(main_context_, FALSE);

    const char* disable_wv = std::getenv("BITCOMPASS_DISABLE_WEBVIEW");
    if (disable_wv && std::strcmp(disable_wv, "1") == 0) {
        std::cerr << "[WebEngine] BITCOMPASS_DISABLE_WEBVIEW=1; running in UI/input mode\n";
        initialized_ = true;
        return true;
    }

    // Debian Bookworm ships libWPEBackend-fdo only (no libWPEBackend-default.so).
    if (!wpe_loader_init("libWPEBackend-fdo-1.0.so")) {
        std::cerr << "[WebEngine] wpe_loader_init(libWPEBackend-fdo-1.0.so) failed\n";
        shutdown();
        return false;
    }

    // Prefer zero-copy EGL only when the *current* SDL GLES context shares an
    // EGLDisplay that can import dmabuf. Never call eglGetDisplay(DEFAULT) as a
    // fallback — that creates a second display and frames stay black.
    // BITCOMPASS_FORCE_SHM=1 skips EGL (needed when GBM/dmabuf export stalls,
    // e.g. some VMware SVGA3D hosts advertise import but never deliver frames).
    const char* force_shm = std::getenv("BITCOMPASS_FORCE_SHM");
    const bool want_shm = force_shm && std::strcmp(force_shm, "1") == 0;
    const EGLDisplay egl_display = eglGetCurrentDisplay();
    const bool use_egl =
        !want_shm && egl_display != EGL_NO_DISPLAY && eglDisplayHasDmaBufImport(egl_display);

    if (use_egl) {
        EGLint major = 0;
        EGLint minor = 0;
        eglInitialize(egl_display, &major, &minor);
        if (!wpe_fdo_initialize_for_egl_display(egl_display)) {
            std::cerr << "[WebEngine] wpe_fdo_initialize_for_egl_display failed\n";
            shutdown();
            return false;
        }

        gl_egl_image_target_texture_2d_ = reinterpret_cast<GlEglImageTargetTexture2DOES>(
            eglGetProcAddress("glEGLImageTargetTexture2DOES"));
        if (!gl_egl_image_target_texture_2d_) {
            std::cerr << "[WebEngine] glEGLImageTargetTexture2DOES unavailable "
                         "(need GL_OES_EGL_image)\n";
            shutdown();
            return false;
        }

        static struct wpe_view_backend_exportable_fdo_egl_client kEglClient = {
            onExportEglImage,     // legacy EGLImageKHR
            onExportFdoEglImage,  // preferred wpe_fdo_egl_exported_image (dmabuf/GBM)
            onExportedShmBuffer,  // rare CPU fallback under EGL backend
            nullptr,
            nullptr,
        };

        exportable_fdo_ = wpe_view_backend_exportable_fdo_egl_create(
            &kEglClient,
            this,
            static_cast<uint32_t>(viewport_width_),
            static_cast<uint32_t>(viewport_height_));
        shm_backend_ = false;

        if (!exportable_fdo_) {
            std::cerr << "[WebEngine] Failed to create wpe_view_backend_exportable_fdo_egl\n";
            shutdown();
            return false;
        }
        std::cout << "[WebEngine] Backend: EGL/dmabuf (zero-copy)\n";
    } else {
        if (want_shm) {
            std::cout << "[WebEngine] BITCOMPASS_FORCE_SHM=1; using SHM exportable\n";
        } else if (egl_display == EGL_NO_DISPLAY) {
            std::cout << "[WebEngine] No current EGLDisplay; using SHM exportable\n";
        } else {
            std::cout << "[WebEngine] EGL_EXT_image_dma_buf_import missing; using SHM\n";
        }

        if (!wpe_fdo_initialize_shm()) {
            std::cerr << "[WebEngine] wpe_fdo_initialize_shm failed\n";
            shutdown();
            return false;
        }

        static struct wpe_view_backend_exportable_fdo_client kShmClient = {
            nullptr,              // wl_resource buffers unused
            nullptr,              // raw dmabuf unused
            onExportedShmBuffer,  // CPU pixels → GL texture
            nullptr,
            nullptr,
        };

        exportable_fdo_ = wpe_view_backend_exportable_fdo_create(
            &kShmClient,
            this,
            static_cast<uint32_t>(viewport_width_),
            static_cast<uint32_t>(viewport_height_));
        shm_backend_ = true;

        if (!exportable_fdo_) {
            std::cerr << "[WebEngine] Failed to create wpe_view_backend_exportable_fdo (SHM)\n";
            shutdown();
            return false;
        }
        std::cout << "[WebEngine] Backend: SHM (CPU upload)\n";
    }

    view_backend_ = wpe_view_backend_exportable_fdo_get_view_backend(exportable_fdo_);
    if (!view_backend_) {
        std::cerr << "[WebEngine] Failed to acquire wpe_view_backend\n";
        shutdown();
        return false;
    }

    WebKitWebViewBackend* wk_backend = webkit_web_view_backend_new(
        view_backend_,
        &WebEngine::destroyExportableFdo,
        exportable_fdo_);
    if (!wk_backend) {
        std::cerr << "[WebEngine] Failed to create WebKitWebViewBackend\n";
        shutdown();
        return false;
    }
    exportable_owned_by_webkit_ = true;

    web_context_ = createLowMemoryContext();
    if (!web_context_) {
        shutdown();
        return false;
    }
    WebKitWebContext* context = web_context_;
#if !defined(BITCOMPASS_WPE_API_2)
    // Nested Wayland compositor needs host DRI access from the WebProcess.
    // On API 2.0 use WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 at runtime instead.
    webkit_web_context_set_sandbox_enabled(context, FALSE);
#endif

    WebKitSettings* settings = webkit_settings_new();
    applyMemoryOptimizations(context, settings);

    if (!user_agent.empty()) {
        webkit_settings_set_user_agent(settings, user_agent.c_str());
    }

    // Activity state BEFORE WebView construction (matches gst wpesrc / cog).
    wpe_view_backend_dispatch_set_size(
        view_backend_,
        static_cast<uint32_t>(viewport_width_),
        static_cast<uint32_t>(viewport_height_));
    wpe_view_backend_add_activity_state(
        view_backend_,
        wpe_view_activity_state_visible |
            wpe_view_activity_state_focused |
            wpe_view_activity_state_in_window);

    WebKitUserContentManager* content_manager = webkit_user_content_manager_new();
    installDarkColorSchemePreference(content_manager);
    installEditableFocusBridge(content_manager);

    // Match gst-plugins-bad wpesrc: construct with backend (+ context) properties.
#if defined(BITCOMPASS_WPE_API_2)
    web_view_ = WEBKIT_WEB_VIEW(g_object_new(
        WEBKIT_TYPE_WEB_VIEW,
        "backend",
        wk_backend,
        "web-context",
        context,
        "network-session",
        network_session_,
        "settings",
        settings,
        "user-content-manager",
        content_manager,
        nullptr));
#else
    web_view_ = WEBKIT_WEB_VIEW(g_object_new(
        WEBKIT_TYPE_WEB_VIEW,
        "backend",
        wk_backend,
        "web-context",
        context,
        "settings",
        settings,
        "user-content-manager",
        content_manager,
        nullptr));
#endif
    g_object_unref(settings);
    g_object_unref(content_manager);

    if (!web_view_) {
        std::cerr << "[WebEngine] Failed to instantiate WebKitWebView\n";
        exportable_owned_by_webkit_ = false;
        exportable_fdo_ = nullptr;
        view_backend_ = nullptr;
        shutdown();
        return false;
    }

    webkit_web_view_set_zoom_level(web_view_, zoom_level_);

    g_signal_connect(web_view_, "load-changed", G_CALLBACK(onLoadChanged), this);
    g_signal_connect(web_view_, "decide-policy", G_CALLBACK(onDecidePolicy), this);

    // Re-assert activity AFTER WebKit attaches its backend client (edge-trigger).
    wpe_view_backend_remove_activity_state(
        view_backend_,
        wpe_view_activity_state_visible |
            wpe_view_activity_state_focused |
            wpe_view_activity_state_in_window);
    wpe_view_backend_add_activity_state(
        view_backend_,
        wpe_view_activity_state_visible |
            wpe_view_activity_state_focused |
            wpe_view_activity_state_in_window);
    wpe_view_backend_dispatch_set_size(
        view_backend_,
        static_cast<uint32_t>(viewport_width_),
        static_cast<uint32_t>(viewport_height_));

    initialized_ = true;
    std::cout << "[WebEngine] WebKitWebView ready ("
              << (shm_backend_ ? "SHM" : "EGL") << " exportable, " << viewport_width_ << "x"
              << viewport_height_ << ", zoom=" << zoom_level_ << ")\n";
    loadUrl(initial_url);
    return true;
}

void WebEngine::shutdown() {
    releaseGlTexture();

    if (web_view_) {
        g_signal_handlers_disconnect_by_data(web_view_, this);
        webkit_web_view_stop_loading(web_view_);
        if (exportable_owned_by_webkit_) {
            exportable_fdo_ = nullptr;
            view_backend_ = nullptr;
        }
        g_object_unref(web_view_);
        web_view_ = nullptr;
        exportable_owned_by_webkit_ = false;
    }

    if (exportable_fdo_ && !exportable_owned_by_webkit_) {
        wpe_view_backend_exportable_fdo_destroy(exportable_fdo_);
    }
    exportable_fdo_ = nullptr;
    view_backend_ = nullptr;
    exportable_owned_by_webkit_ = false;
    shm_backend_ = false;
    last_exported_image_ = nullptr;
    gl_egl_image_target_texture_2d_ = nullptr;

#if defined(BITCOMPASS_WPE_API_2)
    if (network_session_) {
        WebKitWebsiteDataManager* manager =
            webkit_network_session_get_website_data_manager(network_session_);
        if (manager) {
            webkit_website_data_manager_clear(
                manager,
                WEBKIT_WEBSITE_DATA_MEMORY_CACHE,
                0,
                nullptr,
                nullptr,
                nullptr);
        }
        g_object_unref(network_session_);
        network_session_ = nullptr;
    }
    if (web_context_) {
        g_object_unref(web_context_);
        web_context_ = nullptr;
    }
#else
    if (web_context_) {
        webkit_web_context_clear_cache(web_context_);
        g_object_unref(web_context_);
        web_context_ = nullptr;
    }
#endif

    if (main_loop_) {
        g_main_loop_unref(main_loop_);
        main_loop_ = nullptr;
    }

    if (main_context_) {
        g_main_context_unref(main_context_);
        main_context_ = nullptr;
    }

    text_input_focused_ = false;
    last_click_hit_editable_ = false;
    last_click_hit_resolved_ = false;
    initialized_ = false;
}

void WebEngine::pollEvents() {
    if (!initialized_ || !main_context_) {
        return;
    }
    // Drain ready sources, then allow a short blocking poll so nested Wayland
    // clients (WPEWebProcess) can complete roundtrips without waiting a full
    // SDL frame. Cap at ~4ms to keep UI responsive.
    while (g_main_context_iteration(main_context_, FALSE)) {
    }
    if (!g_main_context_pending(main_context_)) {
        GSource* wake = g_timeout_source_new(2);
        g_source_set_callback(
            wake,
            [](gpointer) -> gboolean { return G_SOURCE_REMOVE; },
            nullptr,
            nullptr);
        g_source_attach(wake, main_context_);
        g_source_unref(wake);
        g_main_context_iteration(main_context_, TRUE);
    }
    while (g_main_context_iteration(main_context_, FALSE)) {
    }
}

void WebEngine::loadStartPage() {
    if (!initialized_ || !web_view_) {
        return;
    }
    current_url_ = kHomeInternalUrl;
    text_input_focused_ = false;
    last_click_hit_editable_ = false;
    last_click_hit_resolved_ = false;
    is_loading_ = true;
    // file:// is blocked; load_html keeps the launcher local and allocation-cheap.
    webkit_web_view_load_html(web_view_, kStartPageHtml, kHomeInternalUrl);
}

void WebEngine::loadUrl(const std::string& url) {
    if (!initialized_) {
        return;
    }
    const std::string target = normalizeUrl(url);
    if (target == kHomeInternalUrl ||
        target.rfind("bitcompass://home", 0) == 0) {
        loadStartPage();
        return;
    }
    if (isBlockedUri(target)) {
        ++blocked_count_;
        std::cout << "[WebEngine] Blocked URL: " << target << "\n";
        return;
    }
    current_url_ = target;
    if (web_view_) {
        is_loading_ = true;
        webkit_web_view_load_uri(web_view_, target.c_str());
    }
}

void WebEngine::reload() {
    if (!initialized_ || !web_view_) {
        return;
    }
    if (current_url_ == kHomeInternalUrl ||
        current_url_.rfind("bitcompass://home", 0) == 0) {
        loadStartPage();
        return;
    }
    is_loading_ = true;
    webkit_web_view_reload(web_view_);
}

bool WebEngine::goBack() {
    if (!initialized_ || !web_view_ || !webkit_web_view_can_go_back(web_view_)) {
        return false;
    }
    is_loading_ = true;
    webkit_web_view_go_back(web_view_);
    return true;
}

void WebEngine::setZoomLevel(double zoom) {
    zoom_level_ = std::max(0.25, zoom);
    if (initialized_ && web_view_) {
        webkit_web_view_set_zoom_level(web_view_, zoom_level_);
    }
}

void WebEngine::setViewportSize(int width, int height) {
    viewport_width_ = std::max(64, width);
    viewport_height_ = std::max(64, height);
    if (initialized_ && view_backend_) {
        wpe_view_backend_dispatch_set_size(
            view_backend_,
            static_cast<uint32_t>(viewport_width_),
            static_cast<uint32_t>(viewport_height_));
    }
    if (initialized_ && exportable_fdo_) {
        wpe_view_backend_exportable_fdo_dispatch_frame_complete(exportable_fdo_);
    }
}

void WebEngine::sendPointerMove(int x, int y) {
    pointer_x_ = std::clamp(x, 0, viewport_width_ - 1);
    pointer_y_ = std::clamp(y, 0, viewport_height_ - 1);
    if (!isWebViewActive() || !view_backend_) {
        return;
    }

    struct wpe_input_pointer_event ev {};
    ev.type = wpe_input_pointer_event_type_motion;
    ev.time = getEventTimestampMs();
    ev.x = pointer_x_;
    ev.y = pointer_y_;
    ev.button = 0;
    ev.state = 0;
    ev.modifiers = pointer_modifiers_;
    wpe_view_backend_dispatch_pointer_event(view_backend_, &ev);
}

void WebEngine::sendPointerClick(int x, int y, bool pressed) {
    pointer_x_ = std::clamp(x, 0, viewport_width_ - 1);
    pointer_y_ = std::clamp(y, 0, viewport_height_ - 1);
    if (pressed) {
        pointer_modifiers_ |= wpe_input_pointer_modifier_button1;
    } else {
        pointer_modifiers_ &= ~static_cast<uint32_t>(wpe_input_pointer_modifier_button1);
    }

    if (!isWebViewActive() || !view_backend_) {
        return;
    }

    struct wpe_input_pointer_event ev {};
    ev.type = wpe_input_pointer_event_type_button;
    ev.time = getEventTimestampMs();
    ev.x = pointer_x_;
    ev.y = pointer_y_;
    ev.button = 1;
    ev.state = pressed ? 1 : 0;
    ev.modifiers = pointer_modifiers_;
    wpe_view_backend_dispatch_pointer_event(view_backend_, &ev);
}

void WebEngine::sendScroll(int x, int y, int delta_x, int delta_y) {
    pointer_x_ = std::clamp(x, 0, viewport_width_ - 1);
    pointer_y_ = std::clamp(y, 0, viewport_height_ - 1);
    if (!isWebViewActive() || !view_backend_) {
        return;
    }

    // Clamp oversized deltas so delayed axis events do not jump half a page.
    const int max_step = static_cast<int>(std::lround(kMaxScrollDeltaPxPerFrame));
    const int32_t step_y = static_cast<int32_t>(
        std::clamp(delta_y, -max_step, max_step));
    const int32_t step_x = static_cast<int32_t>(
        std::clamp(delta_x, -max_step, max_step));
    if (step_y == 0 && step_x == 0) {
        return;
    }

    struct wpe_input_axis_event ev {};
    ev.type = wpe_input_axis_event_type_motion_smooth;
    ev.time = getEventTimestampMs();
    ev.x = pointer_x_;
    ev.y = pointer_y_;
    ev.axis = (step_y != 0) ? 0u : 1u;
    ev.value = (step_y != 0) ? step_y : step_x;
    ev.modifiers = pointer_modifiers_;
    wpe_view_backend_dispatch_axis_event(view_backend_, &ev);
}

void WebEngine::dispatchKeySym(
    uint32_t keysym,
    uint32_t hardware_keycode,
    bool pressed,
    uint32_t extra_modifiers) {
    if (!isWebViewActive() || !view_backend_) {
        return;
    }

    struct wpe_input_keyboard_event ev {};
    ev.time = getEventTimestampMs();
    ev.key_code = keysym;
    ev.hardware_key_code = hardware_keycode;
    ev.pressed = pressed;
    ev.modifiers = pointer_modifiers_ | extra_modifiers;
    wpe_view_backend_dispatch_keyboard_event(view_backend_, &ev);
}

void WebEngine::sendKeyCharacter(const std::string& text) {
    // Decode UTF-8 → Unicode → XKB keysym (needed for á, ñ, ü, ç, ß, …).
    std::size_t i = 0;
    while (i < text.size()) {
        const auto b0 = static_cast<unsigned char>(text[i]);
        uint32_t cp = 0;
        int len = 0;
        if (b0 < 0x80) {
            cp = b0;
            len = 1;
        } else if ((b0 & 0xE0) == 0xC0 && i + 1 < text.size()) {
            cp = (b0 & 0x1F) << 6;
            cp |= static_cast<unsigned char>(text[i + 1]) & 0x3F;
            len = 2;
        } else if ((b0 & 0xF0) == 0xE0 && i + 2 < text.size()) {
            cp = (b0 & 0x0F) << 12;
            cp |= (static_cast<unsigned char>(text[i + 1]) & 0x3F) << 6;
            cp |= static_cast<unsigned char>(text[i + 2]) & 0x3F;
            len = 3;
        } else if ((b0 & 0xF8) == 0xF0 && i + 3 < text.size()) {
            cp = (b0 & 0x07) << 18;
            cp |= (static_cast<unsigned char>(text[i + 1]) & 0x3F) << 12;
            cp |= (static_cast<unsigned char>(text[i + 2]) & 0x3F) << 6;
            cp |= static_cast<unsigned char>(text[i + 3]) & 0x3F;
            len = 4;
        } else {
            ++i;
            continue;
        }
        i += static_cast<std::size_t>(len);

        uint32_t sym = xkb_utf32_to_keysym(cp);
        if (sym == XKB_KEY_NoSymbol) {
            sym = (cp <= 0xFF) ? cp : (0x01000000u | cp);
        }
        dispatchKeySym(sym, sym, true);
        dispatchKeySym(sym, sym, false);
    }
}

void WebEngine::sendKeyBackspace() {
    constexpr uint32_t kBackspaceSym = 0xff08;
    dispatchKeySym(kBackspaceSym, 22, true);
    dispatchKeySym(kBackspaceSym, 22, false);
}

void WebEngine::sendKeyClear() {
    // Select-all then delete — works for typical <input>/<textarea> fields.
    constexpr uint32_t kASym = 'a';
    constexpr uint32_t kCtrl = wpe_input_keyboard_modifier_control;
    dispatchKeySym(kASym, 38, true, kCtrl);
    dispatchKeySym(kASym, 38, false, kCtrl);
    sendKeyBackspace();
}

void WebEngine::sendKeyEnter() {
    constexpr uint32_t kReturnSym = 0xff0d;
    dispatchKeySym(kReturnSym, 36, true);
    dispatchKeySym(kReturnSym, 36, false);
}

}  // namespace bitcompass
