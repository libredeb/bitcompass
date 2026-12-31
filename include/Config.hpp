#pragma once

#include <cstdint>

namespace bitcompass {

// Display & Window Configuration (HyperPixel 4.0 Square)
inline constexpr int kScreenWidth = 720;
inline constexpr int kScreenHeight = 720;
inline constexpr const char* kWindowTitle = "BitCompass";

// OpenGL ES 2.0 Context Attributes
inline constexpr int kGlesMajorVersion = 2;
inline constexpr int kGlesMinorVersion = 0;

// Mobile-First Web Rendering Defaults (4-inch 720x720 display)
inline constexpr double kDefaultZoomLevel = 1.5;  // ~480px logical viewport width
// Startup loads the internal shortcut grid (see StartPageHtml.hpp), not a remote site.
inline constexpr const char* kDefaultHomeUrl = "bitcompass://home";
inline constexpr const char* kMobileUserAgent =
    "Mozilla/5.0 (Linux; Android 13; Pixel 7) AppleWebKit/537.36 "
    "(KHTML, like Gecko) Chrome/124.0.0.0 Mobile Safari/537.36";
// Prefer site dark themes when the engine/page honors color-scheme / meta tags.
inline constexpr bool kPreferDarkColorScheme = true;
// Runtime window / task-manager icon (overridable via BITCOMPASS_ICON_PATH).
inline constexpr const char* kAppIconRelativePath = "data/icons/bitcompass.png";
// UI font with Latin Extended (á, ñ, ü, ç, ß, œ…) for the multilingual OSK.
inline constexpr const char* kUiFontPath = "/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf";
inline constexpr const char* kUiFontFallbackPath =
    "/usr/share/fonts/truetype/freefont/FreeSans.ttf";
inline constexpr float kUiFontSizePx = 18.0f;

// Tested SDL2 GameControllerDB Mapping String (Arduino Leonardo / GamerCard)
inline constexpr const char* kGamepadMappingString =
    "03000000412300003680000001010000,Arduino Leonardo,"
    "a:b0,b:b1,x:b3,y:b4,back:b10,start:b11,leftshoulder:b5,rightshoulder:b6,"
    "dpdown:+a1,dpleft:-a0,dpright:+a0,dpup:-a1,leftx:a0,lefty:a1,platform:Linux";

// Virtual Pointer & Scrolling Tuning (720×720 / ~4" — favor precision over speed)
inline constexpr float kCursorBaseSpeedPxPerSec = 140.0f;
inline constexpr float kCursorMaxSpeedPxPerSec = 480.0f;
inline constexpr float kCursorAccelRampSec = 1.15f;
// Stick magnitude raised to this power: >1 softens small tilts for fine aiming.
inline constexpr float kCursorResponseExponent = 1.75f;
inline constexpr int16_t kAxisDeadzone = 9000;  // Out of +-32767 for axes a0/a1
// L/R continuous scroll — keep modest so WPE axis deltas stay smooth on 720px.
inline constexpr float kScrollSpeedPxPerSec = 360.0f;
inline constexpr float kEdgeScrollSpeedPxPerSec = 280.0f;
// Cap per-frame axis delta to avoid WebKit applying one huge jump after buffering.
inline constexpr float kMaxScrollDeltaPxPerFrame = 28.0f;

// Verified Physical Button Indices (SDL_JoyButtonEvent.button)
inline constexpr uint8_t kBtnA = 0;              // a:b0 -> Left Click
inline constexpr uint8_t kBtnB = 1;              // b:b1 -> Backspace (typing) / Browser Back
inline constexpr uint8_t kBtnX = 3;              // x:b3 -> Dismiss OSK / Reload
inline constexpr uint8_t kBtnY = 4;              // y:b4 -> Dismiss OSK
inline constexpr uint8_t kBtnShoulderL = 5;      // leftshoulder:b5 -> Fast Scroll Up
inline constexpr uint8_t kBtnShoulderR = 6;     // rightshoulder:b6 -> Fast Scroll Down
inline constexpr uint8_t kBtnSelectBack = 10;    // back:b10 -> Toggle Top Bar
inline constexpr uint8_t kBtnStart = 11;         // start:b11 -> Toggle OSK

// Verified Axis Indices (SDL_JoyAxisEvent.axis)
inline constexpr uint8_t kAxisX = 0;             // a0 -> Horizontal D-Pad / LeftX
inline constexpr uint8_t kAxisY = 1;             // a1 -> Vertical D-Pad / LeftY

// Memory Budget Guardrails (Raspberry Pi Zero 2 W = 512 MB RAM)
inline constexpr std::size_t kMaxCacheModelBytes = 16 * 1024 * 1024;  // 16 MB soft cap
// WebKit memory-pressure limit for the shared web process (MiB).
inline constexpr unsigned kWebProcessMemoryLimitMiB = 180;

}  // namespace bitcompass