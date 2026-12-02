#pragma once

#include <SDL2/SDL.h>
#include <cstdint>
#include <vector>

namespace bitcompass {

enum class ActionType {
    None,
    LeftClick,
    BrowserBack,
    Backspace,
    QuickAction,
    ToggleOSK,
    ToggleTopBar
};

struct InputAction {
    ActionType type = ActionType::None;
    float cursor_x = 0.0f;
    float cursor_y = 0.0f;
};

struct InputFrameState {
    float cursor_x = 360.0f;
    float cursor_y = 360.0f;
    float scroll_delta_y = 0.0f;  // Positive = scroll down, Negative = scroll up
    int nav_dx = 0;               // Discrete D-Pad step (-1, 0, +1) for OSK grid
    int nav_dy = 0;               // Discrete D-Pad step (-1, 0, +1) for OSK grid
    std::vector<InputAction> actions;
};

class InputManager {
public:
    InputManager(int screen_width, int screen_height);
    ~InputManager();

    InputManager(const InputManager&) = delete;
    InputManager& operator=(const InputManager&) = delete;

    bool init();
    void shutdown();

    void processEvent(const SDL_Event& event);
    // When freeze_cursor is true (OSK open), stick/D-Pad only emits nav steps — pointer stays put.
    InputFrameState update(float delta_seconds, bool freeze_cursor = false);

    float cursorX() const noexcept { return cursor_x_; }
    float cursorY() const noexcept { return cursor_y_; }
    void setCursorPosition(float x, float y);

private:
    void openFirstJoystick();
    void handleJoyAxis(const SDL_JoyAxisEvent& e);
    void handleJoyButtonDown(const SDL_JoyButtonEvent& e);
    void handleKeyDown(const SDL_KeyboardEvent& e);

    float normalizeAxis(int16_t raw_value) const noexcept;
    void emitAction(ActionType type);

    int screen_width_;
    int screen_height_;

    SDL_Joystick* joystick_ = nullptr;
    SDL_JoystickID joystick_id_ = -1;

    float cursor_x_ = 360.0f;
    float cursor_y_ = 360.0f;

    float axis_x_norm_ = 0.0f;
    float axis_y_norm_ = 0.0f;
    float move_hold_time_ = 0.0f;

    int last_step_x_ = 0;
    int last_step_y_ = 0;
    float repeat_timer_x_ = 0.0f;
    float repeat_timer_y_ = 0.0f;

    bool scroll_up_held_ = false;
    bool scroll_down_held_ = false;

    std::vector<InputAction> pending_actions_;
};

}  // namespace bitcompass