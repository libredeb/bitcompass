#include "InputManager.hpp"
#include "Config.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>

namespace bitcompass {

namespace {
constexpr float kInitialRepeatDelaySec = 0.32f;
constexpr float kRepeatIntervalSec = 0.11f;
constexpr float kStepThreshold = 0.55f;
constexpr float kEdgeScrollZonePx = 56.0f;
// Stick must push into the edge so resting on the border does not scroll by accident.
constexpr float kEdgeScrollStickThreshold = 0.35f;
}  // namespace

InputManager::InputManager(int screen_width, int screen_height)
    : screen_width_(screen_width),
      screen_height_(screen_height),
      cursor_x_(static_cast<float>(screen_width) * 0.5f),
      cursor_y_(static_cast<float>(screen_height) * 0.5f) {}

InputManager::~InputManager() {
    shutdown();
}

bool InputManager::init() {
    SDL_GameControllerAddMapping(kGamepadMappingString);
    openFirstJoystick();
    return true;
}

void InputManager::shutdown() {
    if (joystick_) {
        SDL_JoystickClose(joystick_);
        joystick_ = nullptr;
        joystick_id_ = -1;
    }
}

void InputManager::openFirstJoystick() {
    if (joystick_) {
        return;
    }

    int num_joysticks = SDL_NumJoysticks();
    for (int i = 0; i < num_joysticks; ++i) {
        if (SDL_IsGameController(i)) {
            SDL_GameController* gc = SDL_GameControllerOpen(i);
            if (gc) {
                joystick_ = SDL_GameControllerGetJoystick(gc);
                joystick_id_ = SDL_JoystickInstanceID(joystick_);
                std::cout << "[InputManager] Opened GameController: "
                          << SDL_GameControllerName(gc) << " (id=" << joystick_id_ << ")\n";
                return;
            }
        } else {
            SDL_Joystick* js = SDL_JoystickOpen(i);
            if (js) {
                joystick_ = js;
                joystick_id_ = SDL_JoystickInstanceID(joystick_);
                std::cout << "[InputManager] Opened Joystick: "
                          << (SDL_JoystickName(js) ? SDL_JoystickName(js) : "Unknown")
                          << " (id=" << joystick_id_ << ")\n";
                return;
            }
        }
    }
}

void InputManager::setCursorPosition(float x, float y) {
    cursor_x_ = std::clamp(x, 0.0f, static_cast<float>(screen_width_ - 1));
    cursor_y_ = std::clamp(y, 0.0f, static_cast<float>(screen_height_ - 1));
}

float InputManager::normalizeAxis(int16_t raw_value) const noexcept {
    const int abs_val = std::abs(static_cast<int>(raw_value));
    if (abs_val <= static_cast<int>(kAxisDeadzone)) {
        return 0.0f;
    }

    constexpr float kMaxVal = 32767.0f;
    const float span = kMaxVal - static_cast<float>(kAxisDeadzone);
    const float sign = (raw_value < 0) ? -1.0f : 1.0f;
    const float mag = (static_cast<float>(abs_val) - static_cast<float>(kAxisDeadzone)) / span;
    return sign * std::clamp(mag, 0.0f, 1.0f);
}

void InputManager::emitAction(ActionType type) {
    InputAction act;
    act.type = type;
    act.cursor_x = cursor_x_;
    act.cursor_y = cursor_y_;
    pending_actions_.push_back(act);
}

void InputManager::processEvent(const SDL_Event& event) {
    switch (event.type) {
        case SDL_MOUSEMOTION:
            setCursorPosition(
                static_cast<float>(event.motion.x),
                static_cast<float>(event.motion.y));
            break;

        case SDL_MOUSEBUTTONDOWN:
            if (event.button.button == SDL_BUTTON_LEFT) {
                setCursorPosition(
                    static_cast<float>(event.button.x),
                    static_cast<float>(event.button.y));
                emitAction(ActionType::LeftClick);
            }
            break;

        case SDL_JOYDEVICEADDED:
            if (!joystick_) {
                openFirstJoystick();
            }
            break;

        case SDL_JOYDEVICEREMOVED:
            if (joystick_ && event.jdevice.which == joystick_id_) {
                std::cout << "[InputManager] Gamepad disconnected\n";
                joystick_ = nullptr;
                joystick_id_ = -1;
                axis_x_norm_ = 0.0f;
                axis_y_norm_ = 0.0f;
                scroll_up_held_ = false;
                scroll_down_held_ = false;
            }
            break;

        case SDL_JOYAXISMOTION:
            handleJoyAxis(event.jaxis);
            break;

        case SDL_JOYBUTTONDOWN:
            handleJoyButtonDown(event.jbutton);
            break;

        case SDL_JOYBUTTONUP:
            if (event.jbutton.which == joystick_id_) {
                if (event.jbutton.button == kBtnShoulderL) {
                    scroll_up_held_ = false;
                } else if (event.jbutton.button == kBtnShoulderR) {
                    scroll_down_held_ = false;
                }
            }
            break;

        case SDL_KEYDOWN:
            handleKeyDown(event.key);
            break;

        case SDL_KEYUP:
            if (event.key.keysym.sym == SDLK_q) {
                scroll_up_held_ = false;
            } else if (event.key.keysym.sym == SDLK_e) {
                scroll_down_held_ = false;
            }
            break;

        default:
            break;
    }
}

void InputManager::handleJoyAxis(const SDL_JoyAxisEvent& e) {
    if (e.which != joystick_id_) {
        return;
    }

    if (e.axis == kAxisX) {
        axis_x_norm_ = normalizeAxis(e.value);
    } else if (e.axis == kAxisY) {
        axis_y_norm_ = normalizeAxis(e.value);
    }
}

void InputManager::handleJoyButtonDown(const SDL_JoyButtonEvent& e) {
    if (e.which != joystick_id_) {
        return;
    }

    switch (e.button) {
        case kBtnA:
            emitAction(ActionType::LeftClick);
            break;
        case kBtnB:
            // main maps this to character delete while typing, else browser back.
            emitAction(ActionType::Backspace);
            break;
        case kBtnX:
            emitAction(ActionType::QuickAction);
            break;
        case kBtnY:
        case kBtnStart:
            emitAction(ActionType::ToggleOSK);
            break;
        case kBtnSelectBack:
            emitAction(ActionType::ToggleTopBar);
            break;
        case kBtnShoulderL:
            scroll_up_held_ = true;
            break;
        case kBtnShoulderR:
            scroll_down_held_ = true;
            break;
        default:
            break;
    }
}

void InputManager::handleKeyDown(const SDL_KeyboardEvent& e) {
    if (e.repeat) {
        return;
    }

    switch (e.keysym.sym) {
        case SDLK_RETURN:
        case SDLK_SPACE:
            emitAction(ActionType::LeftClick);
            break;
        case SDLK_BACKSPACE:
            emitAction(ActionType::Backspace);
            break;
        case SDLK_TAB:
            emitAction(ActionType::ToggleOSK);
            break;
        case SDLK_F1:
            emitAction(ActionType::ToggleTopBar);
            break;
        case SDLK_q:
            scroll_up_held_ = true;
            break;
        case SDLK_e:
            scroll_down_held_ = true;
            break;
        default:
            break;
    }
}

InputFrameState InputManager::update(float delta_seconds, bool freeze_cursor) {
    InputFrameState state;
    const float dt = std::max(0.0f, delta_seconds);

    const uint8_t* keys = SDL_GetKeyboardState(nullptr);
    float vx = axis_x_norm_;
    float vy = axis_y_norm_;

    if (keys) {
        if (keys[SDL_SCANCODE_LEFT]) {
            vx -= 1.0f;
        }
        if (keys[SDL_SCANCODE_RIGHT]) {
            vx += 1.0f;
        }
        if (keys[SDL_SCANCODE_UP]) {
            vy -= 1.0f;
        }
        if (keys[SDL_SCANCODE_DOWN]) {
            vy += 1.0f;
        }
    }

    vx = std::clamp(vx, -1.0f, 1.0f);
    vy = std::clamp(vy, -1.0f, 1.0f);

    const float mag = std::hypot(vx, vy);
    if (!freeze_cursor && mag > 0.001f) {
        move_hold_time_ += dt;
        const float accel_t = std::clamp(move_hold_time_ / kCursorAccelRampSec, 0.0f, 1.0f);
        // Ease-in accel so the first moments stay near base speed.
        const float accel_ease = accel_t * accel_t;
        const float speed_cap = kCursorBaseSpeedPxPerSec +
                                (kCursorMaxSpeedPxPerSec - kCursorBaseSpeedPxPerSec) * accel_ease;
        // Magnitude-scaled response: tiny tilts crawl; full deflection reaches speed_cap.
        const float stick_mag = std::min(1.0f, mag);
        const float response = std::pow(stick_mag, kCursorResponseExponent);
        const float speed = speed_cap * response;

        const float dir_x = vx / mag;
        const float dir_y = vy / mag;
        setCursorPosition(cursor_x_ + dir_x * speed * dt, cursor_y_ + dir_y * speed * dt);
    } else if (mag <= 0.001f) {
        move_hold_time_ = 0.0f;
    } else {
        // Stick held while cursor frozen (OSK): keep accel ramp from restarting wildly.
        move_hold_time_ = 0.0f;
    }

    // Discrete D-Pad step + auto-repeat for OSK grid navigation
    const int step_x = (vx > kStepThreshold) ? 1 : ((vx < -kStepThreshold) ? -1 : 0);
    const int step_y = (vy > kStepThreshold) ? 1 : ((vy < -kStepThreshold) ? -1 : 0);

    if (step_x == 0) {
        last_step_x_ = 0;
        repeat_timer_x_ = 0.0f;
    } else if (step_x != last_step_x_) {
        state.nav_dx = step_x;
        last_step_x_ = step_x;
        repeat_timer_x_ = kInitialRepeatDelaySec;
    } else {
        repeat_timer_x_ -= dt;
        if (repeat_timer_x_ <= 0.0f) {
            state.nav_dx = step_x;
            repeat_timer_x_ = kRepeatIntervalSec;
        }
    }

    if (step_y == 0) {
        last_step_y_ = 0;
        repeat_timer_y_ = 0.0f;
    } else if (step_y != last_step_y_) {
        state.nav_dy = step_y;
        last_step_y_ = step_y;
        repeat_timer_y_ = kInitialRepeatDelaySec;
    } else {
        repeat_timer_y_ -= dt;
        if (repeat_timer_y_ <= 0.0f) {
            state.nav_dy = step_y;
            repeat_timer_y_ = kRepeatIntervalSec;
        }
    }

    // L / R fast vertical scrolling + top/bottom screen border edge scrolling
    float scroll_dir = 0.0f;
    if (scroll_up_held_) {
        scroll_dir -= 1.0f;
    }
    if (scroll_down_held_) {
        scroll_dir += 1.0f;
    }

    float edge_scroll = 0.0f;
    if (!freeze_cursor) {
        if (cursor_y_ <= kEdgeScrollZonePx && vy <= -kEdgeScrollStickThreshold) {
            const float depth = (kEdgeScrollZonePx - cursor_y_) / kEdgeScrollZonePx;
            const float push = std::min(1.0f, -vy);
            edge_scroll -= std::clamp(depth, 0.0f, 1.0f) * push * kEdgeScrollSpeedPxPerSec * dt;
        } else if (cursor_y_ >= static_cast<float>(screen_height_) - kEdgeScrollZonePx &&
                   vy >= kEdgeScrollStickThreshold) {
            const float dist =
                cursor_y_ - (static_cast<float>(screen_height_) - kEdgeScrollZonePx);
            const float depth = dist / kEdgeScrollZonePx;
            const float push = std::min(1.0f, vy);
            edge_scroll += std::clamp(depth, 0.0f, 1.0f) * push * kEdgeScrollSpeedPxPerSec * dt;
        }
    }

    float scroll_delta = (scroll_dir * kScrollSpeedPxPerSec * dt) + edge_scroll;
    scroll_delta = std::clamp(scroll_delta, -kMaxScrollDeltaPxPerFrame, kMaxScrollDeltaPxPerFrame);
    state.scroll_delta_y = scroll_delta;
    state.cursor_x = cursor_x_;
    state.cursor_y = cursor_y_;
    state.actions.swap(pending_actions_);

    return state;
}

}  // namespace bitcompass