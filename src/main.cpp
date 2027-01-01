#include "Config.hpp"
#include "CursorRenderer.hpp"
#include "InputManager.hpp"
#include "UIManager.hpp"
#include "WebEngine.hpp"
#include "WebRenderer.hpp"
#include "WindowManager.hpp"

#include <SDL2/SDL.h>
#include <algorithm>
#include <cmath>
#include <iostream>

int main(int argc, char* argv[]) {
    (void)argc;
    (void)argv;

    bitcompass::WindowManager window(
        bitcompass::kScreenWidth,
        bitcompass::kScreenHeight,
        bitcompass::kWindowTitle);

    if (!window.init()) {
        std::cerr << "[main] Failed to initialize WindowManager\n";
        return 1;
    }

    bitcompass::InputManager input(window.width(), window.height());
    if (!input.init()) {
        std::cerr << "[main] Failed to initialize InputManager\n";
        return 1;
    }

    bitcompass::UIManager ui(window.width(), window.height());
    if (!ui.init(window.sdlWindow(), window.glContext())) {
        std::cerr << "[main] Failed to initialize UIManager\n";
        return 1;
    }

    bitcompass::WebEngine web(
        window.width(),
        window.height() - ui.topBarHeight(),
        bitcompass::kDefaultZoomLevel);
    if (!web.init(bitcompass::kDefaultHomeUrl, bitcompass::kMobileUserAgent)) {
        std::cerr << "[main] Failed to initialize WebEngine\n";
        return 1;
    }

    bitcompass::WebRenderer web_renderer(window.width(), window.height());
    if (!web_renderer.init()) {
        std::cerr << "[main] Failed to initialize WebRenderer\n";
        return 1;
    }

    bitcompass::CursorRenderer cursor(window.width(), window.height());
    if (!cursor.init()) {
        std::cerr << "[main] Failed to initialize CursorRenderer\n";
        return 1;
    }

    bool running = true;
    float click_pulse_timer = 0.0f;
    // Optimistic spinner until WebKit LOAD_STARTED, or timeout on inert clicks.
    bool loading_pulse = false;
    float loading_pulse_age = 0.0f;
    bool was_engine_loading = false;
    int last_top_bar_h = ui.topBarHeight();
    Uint64 last_ticks = SDL_GetPerformanceCounter();
    const double freq = static_cast<double>(SDL_GetPerformanceFrequency());

    const auto pulseLoading = [&]() {
        loading_pulse = true;
        loading_pulse_age = 0.0f;
        ui.setLoading(true);
    };

    while (running) {
        const Uint64 now = SDL_GetPerformanceCounter();
        const float dt = std::clamp(
            static_cast<float>(static_cast<double>(now - last_ticks) / freq),
            0.0f,
            0.1f);
        last_ticks = now;

        SDL_Event event;
        while (SDL_PollEvent(&event)) {
            if (event.type == SDL_QUIT) {
                running = false;
            } else if (event.type == SDL_KEYDOWN && event.key.keysym.sym == SDLK_ESCAPE) {
                running = false;
            }
            ui.processEvent(event);
            input.processEvent(event);
        }

        // Stick/D-Pad moves OSK focus only while the keyboard is up — pointer stays put.
        const bitcompass::InputFrameState frame = input.update(dt, ui.isOSKVisible());

        if (click_pulse_timer > 0.0f) {
            click_pulse_timer = std::max(0.0f, click_pulse_timer - dt);
        }

        if (ui.isOSKVisible() && (frame.nav_dx != 0 || frame.nav_dy != 0)) {
            ui.stepOSKFocus(frame.nav_dx, frame.nav_dy);
        }

        bool left_click_this_frame = false;
        bool backspace_this_frame = false;
        for (const auto& act : frame.actions) {
            switch (act.type) {
                case bitcompass::ActionType::LeftClick:
                    click_pulse_timer = 0.18f;
                    left_click_this_frame = true;
                    break;
                case bitcompass::ActionType::Backspace:
                    backspace_this_frame = true;
                    break;
                case bitcompass::ActionType::BrowserBack:
                    if (web.goBack()) {
                        pulseLoading();
                    }
                    break;
                case bitcompass::ActionType::QuickAction:
                    // X: dismiss OSK if visible; otherwise reload.
                    if (ui.isOSKVisible()) {
                        ui.dismissOSK();
                    } else {
                        pulseLoading();
                        web.reload();
                    }
                    break;
                case bitcompass::ActionType::ToggleOSK:
                    // Y: dismiss when open (do not auto-open — OSK opens via A on URL/input).
                    if (ui.isOSKVisible()) {
                        ui.dismissOSK();
                    }
                    break;
                case bitcompass::ActionType::ToggleTopBar:
                    ui.toggleTopBar();
                    break;
                case bitcompass::ActionType::None:
                    break;
            }
        }

        // Gamepad-first OSK: A activates the D-Pad-focused key (not the key under cursor).
        bool osk_consumed_click = false;
        if (left_click_this_frame && ui.isOSKVisible()) {
            osk_consumed_click = ui.activateFocusedOSKKey();
        }

        // Export callbacks upload/bind GL textures — context must be current.
        SDL_GL_MakeCurrent(window.sdlWindow(), window.glContext());
        web.pollEvents();
        ui.setCurrentUrl(web.currentUrl());

        const bool engine_loading = web.isLoading();
        if (engine_loading) {
            loading_pulse = false;
            loading_pulse_age = 0.0f;
        } else if (was_engine_loading) {
            // LOAD_FINISHED — drop any leftover optimistic pulse.
            loading_pulse = false;
            loading_pulse_age = 0.0f;
        } else if (loading_pulse) {
            loading_pulse_age += dt;
            // Inert clicks (no navigation) must not leave the spinner stuck.
            if (loading_pulse_age > 0.45f) {
                loading_pulse = false;
                loading_pulse_age = 0.0f;
            }
        }
        was_engine_loading = engine_loading;
        ui.setLoading(engine_loading || loading_pulse);

        window.beginFrame(0.08f, 0.09f, 0.12f, 1.0f);

        const int cur_top_bar_h = ui.topBarHeight();
        if (cur_top_bar_h != last_top_bar_h) {
            last_top_bar_h = cur_top_bar_h;
            web.setViewportSize(window.width(), std::max(64, window.height() - cur_top_bar_h));
        }

        // Clicks/moves go to the page only with OSK closed; edge/L/R scroll still works
        // even when the pointer sits on the top chrome (web_y clamped).
        const int web_x = static_cast<int>(frame.cursor_x);
        const int web_y = static_cast<int>(frame.cursor_y) - cur_top_bar_h;
        const bool over_web_region = web_y >= 0;
        const bool over_top_bar =
            cur_top_bar_h > 0 && frame.cursor_y < static_cast<float>(cur_top_bar_h);

        // Same A that dismissed the OSK (ENTER) must not refocus the URL bar: the
        // cursor stays frozen over the chrome and would reopen the keyboard.
        if (left_click_this_frame && !ui.isOSKVisible() && over_top_bar &&
            !osk_consumed_click) {
            ui.tryFocusUrlAt(frame.cursor_x, frame.cursor_y);
        }

        // A already handled by the OSK (e.g. ENTER dismissed it) must NOT be forwarded
        // as a page click: the frozen cursor still sits on the text field and would
        // immediately reopen the keyboard via editable-hit.
        if (over_web_region && !ui.isOSKVisible() && !osk_consumed_click) {
            web.sendPointerMove(web_x, web_y);
            if (left_click_this_frame) {
                // Drop stale hits from a prior A-press, then wait for THIS click's
                // mousedown report (IPC is slower than one ~4ms poll on WPE).
                web.clearEditableClickHit();
                web.sendPointerClick(web_x, web_y, true);
                web.sendPointerClick(web_x, web_y, false);
                if (web.awaitEditableClickHit(48)) {
                    ui.clearUrlFocus();
                    ui.setOSKVisible(true);
                } else {
                    // Home shortcuts / links: spin before WebKit LOAD_STARTED.
                    pulseLoading();
                }
            }
        } else if (over_web_region && !ui.isOSKVisible()) {
            web.sendPointerMove(web_x, web_y);
        }
        if (std::abs(frame.scroll_delta_y) > 0.01f) {
            const int scroll_x = std::clamp(web_x, 0, std::max(0, window.width() - 1));
            const int scroll_y = std::clamp(
                web_y,
                0,
                std::max(0, window.height() - cur_top_bar_h - 1));
            // WPE axis sign is opposite to our stick/edge convention — invert here.
            web.sendScroll(
                scroll_x,
                scroll_y,
                0,
                -static_cast<int>(std::round(frame.scroll_delta_y)));
        }

        if (web.hasFrame()) {
            web_renderer.drawTexture(web.textureId(), cur_top_bar_h);
        }

        ui.beginFrame(
            frame.cursor_x,
            frame.cursor_y,
            left_click_this_frame && !osk_consumed_click);
        // Avoid double-typing: if A already activated the focused OSK key, don't also
        // deliver an ImGui mouse click to whatever key happens to be under the cursor.
        bitcompass::UIFrameOutput ui_out = ui.render(
            frame.cursor_x,
            frame.cursor_y,
            left_click_this_frame && !osk_consumed_click,
            std::abs(frame.scroll_delta_y) > 0.01f);

        // B: delete one character while typing; otherwise navigate back.
        if (backspace_this_frame) {
            if (ui.isOSKVisible() || ui.isUrlFocused() || web.isTextInputFocused()) {
                ui.emitBackspace(ui_out);
            } else if (web.goBack()) {
                pulseLoading();
            }
        }

        if (ui_out.navigate_requested) {
            pulseLoading();
            web.loadUrl(ui_out.target_url);
        }
        if (ui_out.reload_requested) {
            pulseLoading();
            web.reload();
        }
        if (ui_out.back_requested) {
            if (web.goBack()) {
                pulseLoading();
            }
        }

        // OSK keystrokes → WPE (when not editing the URL bar).
        for (const bitcompass::OSKKeyEvent& key : ui_out.osk_events) {
            switch (key.type) {
                case bitcompass::OSKKeyEventType::Character:
                    web.sendKeyCharacter(key.text);
                    break;
                case bitcompass::OSKKeyEventType::Backspace:
                    web.sendKeyBackspace();
                    break;
                case bitcompass::OSKKeyEventType::Clear:
                    web.sendKeyClear();
                    break;
                case bitcompass::OSKKeyEventType::Enter:
                    // Form submit / search — same immediate feedback as link navigation.
                    pulseLoading();
                    web.sendKeyEnter();
                    break;
            }
        }

        // Hide virtual pointer while OSK is up — focus highlight is the only selector.
        if (!ui.isOSKVisible()) {
            cursor.draw(frame.cursor_x, frame.cursor_y, click_pulse_timer > 0.0f, frame.scroll_delta_y);
        }
        window.endFrame();
    }

    cursor.shutdown();
    web_renderer.shutdown();
    web.shutdown();
    ui.shutdown();
    input.shutdown();
    window.shutdown();
    return 0;
}
