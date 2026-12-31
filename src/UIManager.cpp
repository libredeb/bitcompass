#include "UIManager.hpp"
#include "Config.hpp"
#include "StartPageHtml.hpp"

#include "imgui.h"
#include "backends/imgui_impl_sdl2.h"
#include "backends/imgui_impl_opengl3.h"

#include <algorithm>
#include <array>
#include <cctype>
#include <clocale>
#include <cstdlib>
#include <cstring>
#include <iostream>

namespace bitcompass {

namespace {

constexpr int kOSKRows = 4;
// German needs 11 letter slots (ü / ö / ä); other layouts use fewer.
constexpr int kOSKMaxCols = 11;
constexpr int kOSKSlotCount = 11;
constexpr float kOskKeyHeight = 40.0f;
constexpr float kOskPad = 8.0f;
constexpr float kOskItemSpacingY = 6.0f;

using KeyRow = std::array<const char*, kOSKMaxCols>;
using KeyPage = std::array<KeyRow, kOSKRows>;

constexpr KeyRow kDigits = {"1", "2", "3", "4", "5", "6", "7", "8", "9", "0", nullptr};
constexpr KeyRow kSymbols = {"!", "@", "#", "$", "%", "^", "&", "*", "(", ")", nullptr};

// Locale-aware base alphabets (numbers stay on row 0).
constexpr KeyPage kLettersEnLower = {{
    kDigits,
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", nullptr},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", nullptr, nullptr},
    {"z", "x", "c", "v", "b", "n", "m", ".", "/", nullptr, nullptr},
}};
constexpr KeyPage kLettersEnUpper = {{
    kSymbols,
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", nullptr},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", nullptr, nullptr},
    {"Z", "X", "C", "V", "B", "N", "M", ":", "?", nullptr, nullptr},
}};

constexpr KeyPage kLettersEsLower = {{
    kDigits,
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", nullptr},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ñ", nullptr},
    {"z", "x", "c", "v", "b", "n", "m", ".", "/", nullptr, nullptr},
}};
constexpr KeyPage kLettersEsUpper = {{
    kSymbols,
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", nullptr},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "Ñ", nullptr},
    {"Z", "X", "C", "V", "B", "N", "M", ":", "?", nullptr, nullptr},
}};

constexpr KeyPage kLettersDeLower = {{
    kDigits,
    {"q", "w", "e", "r", "t", "z", "u", "i", "o", "p", "ü"},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ö", "ä"},
    {"y", "x", "c", "v", "b", "n", "m", ".", "/", nullptr, nullptr},
}};
constexpr KeyPage kLettersDeUpper = {{
    kSymbols,
    {"Q", "W", "E", "R", "T", "Z", "U", "I", "O", "P", "Ü"},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "Ö", "Ä"},
    {"Y", "X", "C", "V", "B", "N", "M", ":", "?", nullptr, nullptr},
}};

constexpr KeyPage kLettersFrLower = {{
    kDigits,
    {"a", "z", "e", "r", "t", "y", "u", "i", "o", "p", nullptr},
    {"q", "s", "d", "f", "g", "h", "j", "k", "l", "m", nullptr},
    {"w", "x", "c", "v", "b", "n", ".", "/", nullptr, nullptr, nullptr},
}};
constexpr KeyPage kLettersFrUpper = {{
    kSymbols,
    {"A", "Z", "E", "R", "T", "Y", "U", "I", "O", "P", nullptr},
    {"Q", "S", "D", "F", "G", "H", "J", "K", "L", "M", nullptr},
    {"W", "X", "C", "V", "B", "N", ":", "?", nullptr, nullptr, nullptr},
}};

constexpr KeyPage kLettersItLower = {{
    kDigits,
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", nullptr},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", nullptr, nullptr},
    {"z", "x", "c", "v", "b", "n", "m", ".", "/", nullptr, nullptr},
}};
constexpr KeyPage kLettersItUpper = {{
    kSymbols,
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", nullptr},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", nullptr, nullptr},
    {"Z", "X", "C", "V", "B", "N", "M", ":", "?", nullptr, nullptr},
}};

constexpr KeyPage kLettersPtLower = {{
    kDigits,
    {"q", "w", "e", "r", "t", "y", "u", "i", "o", "p", nullptr},
    {"a", "s", "d", "f", "g", "h", "j", "k", "l", "ç", nullptr},
    {"z", "x", "c", "v", "b", "n", "m", ".", "/", nullptr, nullptr},
}};
constexpr KeyPage kLettersPtUpper = {{
    kSymbols,
    {"Q", "W", "E", "R", "T", "Y", "U", "I", "O", "P", nullptr},
    {"A", "S", "D", "F", "G", "H", "J", "K", "L", "Ç", nullptr},
    {"Z", "X", "C", "V", "B", "N", "M", ":", "?", nullptr, nullptr},
}};

// Accents / language-specific characters (UTF-8). Shift shows uppercase variants.
constexpr KeyPage kAccentsEnLower = {{
    {"á", "é", "í", "ó", "ú", "ü", "ñ", "¿", "¡", "€", nullptr},
    {"à", "è", "ì", "ò", "ù", "ç", "'", "\"", "-", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsEnUpper = {{
    {"Á", "É", "Í", "Ó", "Ú", "Ü", "Ñ", "¿", "¡", "€", nullptr},
    {"À", "È", "Ì", "Ò", "Ù", "Ç", "'", "\"", "-", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

constexpr KeyPage kAccentsEsLower = {{
    {"á", "é", "í", "ó", "ú", "ü", "ñ", "¿", "¡", "€", nullptr},
    {"à", "è", "ì", "ò", "ù", "ç", "'", "\"", "-", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsEsUpper = {{
    {"Á", "É", "Í", "Ó", "Ú", "Ü", "Ñ", "¿", "¡", "€", nullptr},
    {"À", "È", "Ì", "Ò", "Ù", "Ç", "'", "\"", "-", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

constexpr KeyPage kAccentsItLower = {{
    {"à", "è", "é", "ì", "ò", "ù", "'", "\"", "€", nullptr, nullptr},
    {"á", "í", "ó", "ú", "ç", ".", ",", "-", "?", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsItUpper = {{
    {"À", "È", "É", "Ì", "Ò", "Ù", "'", "\"", "€", nullptr, nullptr},
    {"Á", "Í", "Ó", "Ú", "Ç", ".", ",", "-", "?", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

constexpr KeyPage kAccentsPtLower = {{
    {"á", "à", "â", "ã", "é", "ê", "í", "ó", "ô", "õ", nullptr},
    {"ú", "ü", "ç", "ñ", "'", "\"", "€", "?", "!", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsPtUpper = {{
    {"Á", "À", "Â", "Ã", "É", "Ê", "Í", "Ó", "Ô", "Õ", nullptr},
    {"Ú", "Ü", "Ç", "Ñ", "'", "\"", "€", "?", "!", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

constexpr KeyPage kAccentsDeLower = {{
    {"ä", "ö", "ü", "ß", "é", "€", "'", "\"", "-", nullptr, nullptr},
    {"á", "à", "ç", ".", ",", "?", "!", ":", ";", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsDeUpper = {{
    {"Ä", "Ö", "Ü", "ẞ", "É", "€", "'", "\"", "-", nullptr, nullptr},
    {"Á", "À", "Ç", ".", ",", "?", "!", ":", ";", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

constexpr KeyPage kAccentsFrLower = {{
    {"à", "â", "æ", "ç", "é", "è", "ê", "ë", "î", "ï", nullptr},
    {"ô", "œ", "ù", "û", "ü", "ÿ", "€", "'", "\"", nullptr, nullptr},
    {"á", "í", "ó", "ú", "ñ", ".", ",", "-", "?", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};
constexpr KeyPage kAccentsFrUpper = {{
    {"À", "Â", "Æ", "Ç", "É", "È", "Ê", "Ë", "Î", "Ï", nullptr},
    {"Ô", "Œ", "Ù", "Û", "Ü", "Ÿ", "€", "'", "\"", nullptr, nullptr},
    {"Á", "Í", "Ó", "Ú", "Ñ", ".", ",", "-", "?", nullptr, nullptr},
    {nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr, nullptr},
}};

enum class OSKSpecialKey {
    Shift,
    Lang,
    Space,
    Accents,
    Clear,
    Backspace,
    Go
};

constexpr int kSpecialKeyCount = 7;

float computeOskHeight() {
    const float letter_block =
        static_cast<float>(kOSKRows) * kOskKeyHeight +
        static_cast<float>(kOSKRows - 1) * kOskItemSpacingY;
    const float spec_h = std::max(36.0f, kOskKeyHeight + kOskItemSpacingY);
    return kOskPad + letter_block + kOskItemSpacingY + spec_h + kOskPad;
}

const KeyPage& lettersPageFor(OSKLanguage lang, bool shifted) {
    switch (lang) {
        case OSKLanguage::Es:
            return shifted ? kLettersEsUpper : kLettersEsLower;
        case OSKLanguage::De:
            return shifted ? kLettersDeUpper : kLettersDeLower;
        case OSKLanguage::Fr:
            return shifted ? kLettersFrUpper : kLettersFrLower;
        case OSKLanguage::It:
            return shifted ? kLettersItUpper : kLettersItLower;
        case OSKLanguage::Pt:
            return shifted ? kLettersPtUpper : kLettersPtLower;
        case OSKLanguage::En:
        case OSKLanguage::Count:
        default:
            return shifted ? kLettersEnUpper : kLettersEnLower;
    }
}

const KeyPage& accentsPageFor(OSKLanguage lang, bool shifted) {
    switch (lang) {
        case OSKLanguage::Es:
            return shifted ? kAccentsEsUpper : kAccentsEsLower;
        case OSKLanguage::It:
            return shifted ? kAccentsItUpper : kAccentsItLower;
        case OSKLanguage::Pt:
            return shifted ? kAccentsPtUpper : kAccentsPtLower;
        case OSKLanguage::De:
            return shifted ? kAccentsDeUpper : kAccentsDeLower;
        case OSKLanguage::Fr:
            return shifted ? kAccentsFrUpper : kAccentsFrLower;
        case OSKLanguage::En:
        case OSKLanguage::Count:
        default:
            return shifted ? kAccentsEnUpper : kAccentsEnLower;
    }
}

OSKLanguage languageFromLocaleTag(const char* locale) {
    if (!locale || std::strlen(locale) < 2) {
        return OSKLanguage::En;
    }
    const char a = static_cast<char>(std::tolower(static_cast<unsigned char>(locale[0])));
    const char b = static_cast<char>(std::tolower(static_cast<unsigned char>(locale[1])));
    if (a == 'e' && b == 's') {
        return OSKLanguage::Es;
    }
    if (a == 'd' && b == 'e') {
        return OSKLanguage::De;
    }
    if (a == 'f' && b == 'r') {
        return OSKLanguage::Fr;
    }
    if (a == 'i' && b == 't') {
        return OSKLanguage::It;
    }
    if (a == 'p' && b == 't') {
        return OSKLanguage::Pt;
    }
    if (a == 'e' && b == 'n') {
        return OSKLanguage::En;
    }
    return OSKLanguage::En;
}

int countKeysInRow(const KeyRow& row) {
    int n = 0;
    for (const char* cell : row) {
        if (cell) {
            ++n;
        }
    }
    return n;
}

void appendToBuffer(char* buf, std::size_t buf_size, const std::string& text) {
    if (!buf || buf_size == 0 || text.empty()) {
        return;
    }
    const std::size_t cur_len = std::strlen(buf);
    if (cur_len + 1 >= buf_size) {
        return;
    }
    const std::size_t space = buf_size - 1 - cur_len;
    const std::size_t to_copy = std::min(space, text.size());
    std::memcpy(buf + cur_len, text.data(), to_copy);
    buf[cur_len + to_copy] = '\0';
}

void backspaceBuffer(char* buf) {
    if (!buf) {
        return;
    }
    const std::size_t len = std::strlen(buf);
    if (len == 0) {
        return;
    }
    // Delete one UTF-8 codepoint (not a single byte).
    std::size_t i = len - 1;
    while (i > 0 && (static_cast<unsigned char>(buf[i]) & 0xC0) == 0x80) {
        --i;
    }
    buf[i] = '\0';
}

void clearBuffer(char* buf) {
    if (buf) {
        buf[0] = '\0';
    }
}

}  // namespace

UIManager::UIManager(int screen_width, int screen_height)
    : screen_width_(screen_width), screen_height_(screen_height) {
    std::snprintf(url_buffer_, sizeof(url_buffer_), "%s", "Home");
    detectLanguageFromLocale();
}

UIManager::~UIManager() {
    shutdown();
}

bool UIManager::init(SDL_Window* window, SDL_GLContext gl_context) {
    if (initialized_) {
        return true;
    }
    if (!window || !gl_context) {
        std::cerr << "[UIManager] Invalid window or GL context\n";
        return false;
    }

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();

    ImGuiIO& io = ImGui::GetIO();
    // Pointer-only interaction: avoid dual keyboard/nav focus fighting the virtual cursor
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableKeyboard;
    io.ConfigFlags &= ~ImGuiConfigFlags_NavEnableGamepad;
    // Prevent imgui_impl_sdl2 from calling SDL_ShowCursor(TRUE) every frame —
    // that re-shows the OS cursor (often stuck at 0,0) on top of our virtual pointer.
    io.ConfigFlags |= ImGuiConfigFlags_NoMouseCursorChange;
    io.MouseDrawCursor = false;
    io.DisplaySize = ImVec2(
        static_cast<float>(screen_width_),
        static_cast<float>(screen_height_));

    applySquareHandheldStyle();
    if (!loadUiFont()) {
        std::cerr << "[UIManager] Warning: Latin UI font missing; accents may render as '?'\n";
    }

    if (!ImGui_ImplSDL2_InitForOpenGL(window, gl_context)) {
        std::cerr << "[UIManager] ImGui_ImplSDL2_InitForOpenGL failed\n";
        ImGui::DestroyContext();
        return false;
    }

    if (!ImGui_ImplOpenGL3_Init("#version 100")) {
        std::cerr << "[UIManager] ImGui_ImplOpenGL3_Init failed\n";
        ImGui_ImplSDL2_Shutdown();
        ImGui::DestroyContext();
        return false;
    }

    initialized_ = true;
    return true;
}

void UIManager::shutdown() {
    if (!initialized_) {
        return;
    }
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplSDL2_Shutdown();
    ImGui::DestroyContext();
    initialized_ = false;
}

void UIManager::processEvent(const SDL_Event& event) {
    if (!initialized_) {
        return;
    }
    // Only forward window/text-input events to ImGui; pointer state is driven by our virtual cursor
    if (event.type == SDL_TEXTINPUT) {
        ImGui_ImplSDL2_ProcessEvent(&event);
    }
}

void UIManager::toggleTopBar() {
    top_bar_visible_ = !top_bar_visible_;
}

void UIManager::toggleOSK() {
    if (osk_visible_) {
        dismissOSK();
    } else {
        setOSKVisible(true);
    }
}

void UIManager::setOSKVisible(bool visible) {
    osk_visible_ = visible;
    if (osk_visible_) {
        osk_row_ = std::clamp(osk_row_, 0, kOSKRows);
        osk_col_ = std::clamp(osk_col_, 0, std::max(0, validKeysInRow(osk_row_) - 1));
    } else {
        url_focused_ = false;
        accents_page_ = false;
        shift_active_ = false;
    }
}

void UIManager::dismissOSK() {
    setOSKVisible(false);
}

void UIManager::clearUrlFocus() {
    url_focused_ = false;
}

void UIManager::setCurrentUrl(const std::string& url) {
    if (!url_focused_) {
        if (url == kHomeInternalUrl || url.rfind("bitcompass://home", 0) == 0) {
            std::snprintf(url_buffer_, sizeof(url_buffer_), "%s", "Home");
        } else {
            std::snprintf(url_buffer_, sizeof(url_buffer_), "%s", url.c_str());
        }
    }
}

void UIManager::setLoading(bool loading) {
    is_loading_ = loading;
}

int UIManager::topBarHeight() const noexcept {
    return top_bar_visible_ ? 52 : 0;
}

float UIManager::oskHeightPx() noexcept {
    return computeOskHeight();
}

void UIManager::applySquareHandheldStyle() {
    ImGuiStyle& style = ImGui::GetStyle();
    style.WindowRounding = 0.0f;
    style.ChildRounding = 4.0f;
    style.FrameRounding = 5.0f;
    style.GrabRounding = 4.0f;
    style.WindowPadding = ImVec2(8.0f, 8.0f);
    style.FramePadding = ImVec2(8.0f, 8.0f);
    style.ItemSpacing = ImVec2(6.0f, 6.0f);

    ImVec4* colors = style.Colors;
    // Fully opaque — avoids empty web/GL textures bleeding through the chrome
    colors[ImGuiCol_WindowBg] = ImVec4(0.09f, 0.10f, 0.13f, 1.00f);
    colors[ImGuiCol_FrameBg] = ImVec4(0.16f, 0.18f, 0.23f, 1.00f);
    colors[ImGuiCol_FrameBgHovered] = ImVec4(0.22f, 0.25f, 0.32f, 1.00f);
    colors[ImGuiCol_FrameBgActive] = ImVec4(0.28f, 0.32f, 0.40f, 1.00f);
    colors[ImGuiCol_Button] = ImVec4(0.18f, 0.21f, 0.27f, 1.00f);
    colors[ImGuiCol_ButtonHovered] = ImVec4(0.26f, 0.34f, 0.46f, 1.00f);
    colors[ImGuiCol_ButtonActive] = ImVec4(0.14f, 0.56f, 0.85f, 1.00f);
    colors[ImGuiCol_Text] = ImVec4(0.95f, 0.96f, 0.98f, 1.00f);
}

bool UIManager::loadUiFont() {
    ImGuiIO& io = ImGui::GetIO();
    io.Fonts->Clear();

    static const ImWchar kRanges[] = {
        0x0020, 0x00FF,  // Basic Latin + Latin-1 Supplement
        0x0100, 0x017F,  // Latin Extended-A (œ, š, …)
        0x0180, 0x024F,  // Latin Extended-B
        0x20AC, 0x20AC,  // Euro sign
        0,
    };

    ImFontConfig cfg;
    cfg.OversampleH = 1;
    cfg.OversampleV = 1;
    cfg.PixelSnapH = true;

    ImFont* font = io.Fonts->AddFontFromFileTTF(kUiFontPath, kUiFontSizePx, &cfg, kRanges);
    if (!font) {
        font = io.Fonts->AddFontFromFileTTF(kUiFontFallbackPath, kUiFontSizePx, &cfg, kRanges);
    }
    if (!font) {
        io.Fonts->AddFontDefault();
        io.FontGlobalScale = 1.25f;
        return false;
    }

    io.FontGlobalScale = 1.0f;
    std::cout << "[UIManager] UI font loaded for multilingual OSK\n";
    return true;
}

void UIManager::detectLanguageFromLocale() {
    // Prefer env vars (LANG / LC_*) — setlocale may still be "C" before main.
    std::setlocale(LC_ALL, "");
    const char* locale = std::getenv("LC_ALL");
    if (!locale || !*locale || std::strcmp(locale, "C") == 0) {
        locale = std::getenv("LC_MESSAGES");
    }
    if (!locale || !*locale || std::strcmp(locale, "C") == 0) {
        locale = std::getenv("LANG");
    }
    if (!locale || !*locale) {
        locale = std::setlocale(LC_CTYPE, nullptr);
    }
    osk_language_ = languageFromLocaleTag(locale);
    std::cout << "[UIManager] OSK layout language: " << languageCode()
              << " (locale=" << (locale ? locale : "?") << ")\n";
}

void UIManager::cycleLanguage() {
    const int next = (static_cast<int>(osk_language_) + 1) % static_cast<int>(OSKLanguage::Count);
    osk_language_ = static_cast<OSKLanguage>(next);
    osk_col_ = std::min(osk_col_, std::max(0, validKeysInRow(osk_row_) - 1));
}

const char* UIManager::languageCode() const noexcept {
    switch (osk_language_) {
        case OSKLanguage::Es:
            return "ES";
        case OSKLanguage::De:
            return "DE";
        case OSKLanguage::Fr:
            return "FR";
        case OSKLanguage::It:
            return "IT";
        case OSKLanguage::Pt:
            return "PT";
        case OSKLanguage::En:
        case OSKLanguage::Count:
        default:
            return "EN";
    }
}

int UIManager::validKeysInRow(int row) const noexcept {
    if (row == kOSKRows) {
        return kSpecialKeyCount;
    }
    if (row < 0 || row >= kOSKRows) {
        return 0;
    }
    const KeyPage& page = accents_page_
                              ? accentsPageFor(osk_language_, shift_active_)
                              : lettersPageFor(osk_language_, shift_active_);
    return countKeysInRow(page[static_cast<std::size_t>(row)]);
}

const char* UIManager::getCharKeyLabel(int row, int col) const noexcept {
    if (row < 0 || row >= kOSKRows || col < 0 || col >= kOSKMaxCols) {
        return nullptr;
    }
    const KeyPage& page = accents_page_
                              ? accentsPageFor(osk_language_, shift_active_)
                              : lettersPageFor(osk_language_, shift_active_);
    return page[static_cast<std::size_t>(row)][static_cast<std::size_t>(col)];
}

void UIManager::stepOSKFocus(int dx, int dy) {
    if (!osk_visible_) {
        return;
    }
    if (dy != 0) {
        int row = osk_row_;
        for (int guard = 0; guard < kOSKRows + 2; ++guard) {
            row = std::clamp(row + dy, 0, kOSKRows);
            if (row == kOSKRows || validKeysInRow(row) > 0) {
                break;
            }
            // Hit the edge while skipping empty accent rows — stop.
            if ((dy < 0 && row == 0) || (dy > 0 && row == kOSKRows - 1)) {
                break;
            }
        }
        // If we landed on an empty letter/accent row, snap to special or first filled.
        if (row < kOSKRows && validKeysInRow(row) == 0) {
            row = (dy > 0) ? kOSKRows : 0;
            while (row < kOSKRows && validKeysInRow(row) == 0) {
                ++row;
            }
        }
        osk_row_ = row;
    }
    const int max_col = std::max(0, validKeysInRow(osk_row_) - 1);
    osk_col_ = std::clamp(osk_col_ + dx, 0, max_col);
}

void UIManager::emitKeyForCell(int row, int col, UIFrameOutput& out) {
    if (row >= 0 && row < kOSKRows) {
        // Map visual focus index → actual non-null cell in the page row.
        int visual = 0;
        const char* label = nullptr;
        for (int c = 0; c < kOSKMaxCols; ++c) {
            const char* cell = getCharKeyLabel(row, c);
            if (!cell) {
                continue;
            }
            if (visual == col) {
                label = cell;
                break;
            }
            ++visual;
        }
        if (label) {
            if (url_focused_) {
                appendToBuffer(url_buffer_, sizeof(url_buffer_), label);
            } else {
                out.osk_events.push_back(OSKKeyEvent{OSKKeyEventType::Character, label});
            }
            if (shift_active_) {
                shift_active_ = false;
            }
        }
        return;
    }

    if (row == kOSKRows) {
        const int idx = std::clamp(col, 0, kSpecialKeyCount - 1);
        const auto skey = static_cast<OSKSpecialKey>(idx);
        switch (skey) {
            case OSKSpecialKey::Shift:
                shift_active_ = !shift_active_;
                break;
            case OSKSpecialKey::Lang:
                cycleLanguage();
                break;
            case OSKSpecialKey::Space:
                if (url_focused_) {
                    appendToBuffer(url_buffer_, sizeof(url_buffer_), " ");
                } else {
                    out.osk_events.push_back(OSKKeyEvent{OSKKeyEventType::Character, " "});
                }
                break;
            case OSKSpecialKey::Accents:
                accents_page_ = !accents_page_;
                osk_row_ = 0;
                osk_col_ = 0;
                break;
            case OSKSpecialKey::Clear:
                emitClear(out);
                break;
            case OSKSpecialKey::Backspace:
                emitBackspace(out);
                break;
            case OSKSpecialKey::Go:
                if (url_focused_) {
                    out.navigate_requested = true;
                    out.target_url = url_buffer_;
                } else {
                    out.osk_events.push_back(OSKKeyEvent{OSKKeyEventType::Enter, ""});
                }
                // ENTER always dismisses the keyboard after committing.
                dismissOSK();
                break;
        }
    }
}

void UIManager::emitBackspace(UIFrameOutput& out) {
    if (url_focused_) {
        backspaceBuffer(url_buffer_);
    } else {
        out.osk_events.push_back(OSKKeyEvent{OSKKeyEventType::Backspace, ""});
    }
}

void UIManager::emitClear(UIFrameOutput& out) {
    if (url_focused_) {
        clearBuffer(url_buffer_);
    } else {
        out.osk_events.push_back(OSKKeyEvent{OSKKeyEventType::Clear, ""});
    }
}

bool UIManager::activateFocusedOSKKey() {
    if (!osk_visible_) {
        return false;
    }
    pending_navigate_ = false;
    pending_navigate_url_.clear();
    UIFrameOutput temp;
    emitKeyForCell(osk_row_, osk_col_, temp);
    if (temp.navigate_requested) {
        pending_navigate_ = true;
        // Must snapshot now: dismissOSK clears url_focused_, and main's setCurrentUrl
        // then rewrites url_buffer_ back to the previous page (e.g. DDG).
        pending_navigate_url_ = temp.target_url;
    }
    if (temp.reload_requested) {
        pending_reload_ = true;
    }
    if (temp.back_requested) {
        pending_back_ = true;
    }
    if (!temp.osk_events.empty()) {
        pending_osk_events_.insert(
            pending_osk_events_.end(),
            temp.osk_events.begin(),
            temp.osk_events.end());
    }
    return true;
}

void UIManager::beginFrame(float cursor_x, float cursor_y, bool left_click_triggered) {
    if (!initialized_) {
        return;
    }
    ImGui_ImplOpenGL3_NewFrame();
    ImGui_ImplSDL2_NewFrame();

    // Override SDL mouse AFTER the backend NewFrame helpers but BEFORE ImGui::NewFrame
    // so MouseClicked[] is derived from our virtual A-button, not a missing OS cursor.
    ImGuiIO& io = ImGui::GetIO();
    io.MousePos = ImVec2(cursor_x, cursor_y);
    io.MouseDown[0] = left_click_triggered;

    ImGui::NewFrame();
}

bool UIManager::tryFocusUrlAt(float cursor_x, float cursor_y) {
    if (!top_bar_visible_ || osk_visible_) {
        return false;
    }
    const float bar_h = static_cast<float>(topBarHeight());
    if (cursor_y < 0.0f || cursor_y >= bar_h) {
        return false;
    }
    // Skip the back chevron hit-box (padding + ~50px).
    constexpr float kBackHitW = 66.0f;
    if (cursor_x < kBackHitW) {
        return false;
    }
    url_focused_ = true;
    // Don't make the user backspace the "Home" label before typing a URL.
    if (std::strcmp(url_buffer_, "Home") == 0) {
        url_buffer_[0] = '\0';
    }
    setOSKVisible(true);
    return true;
}

void UIManager::drawTopBar(UIFrameOutput& out) {
    if (!top_bar_visible_) {
        return;
    }

    const float bar_h = static_cast<float>(topBarHeight());
    ImGui::SetNextWindowPos(ImVec2(0.0f, 0.0f));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(screen_width_), bar_h));

    constexpr ImGuiWindowFlags kBarFlags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoBringToFrontOnFocus;

    ImGui::Begin("##TopBar", nullptr, kBarFlags);

    // Layout: [Back] [URL ........................] [spinner slot]
    // Navigate via OSK ENTER / InputText Enter — no header "Go" button.
    const float widget_h = ImGui::GetFrameHeight();
    const float btn_w = 50.0f;
    const float spinner_area_w = 24.0f;
    const float spacing = ImGui::GetStyle().ItemSpacing.x;
    // Equal top/bottom chrome: ImGui lays out from the top padding by default,
    // which left a larger gap under the controls than above them.
    const float row_y = (bar_h - widget_h) * 0.5f;
    ImGui::SetCursorPos(ImVec2(ImGui::GetStyle().WindowPadding.x, row_y));

    // Vector chevron (Avoid Button("<"): glyph can look like a solid white block on GLES2)
    {
        const ImVec2 btn_min = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##Back", ImVec2(btn_w, widget_h))) {
            out.back_requested = true;
        }
        const bool hovered = ImGui::IsItemHovered();
        const bool active = ImGui::IsItemActive();
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 bg = ImGui::GetColorU32(
            active ? ImGuiCol_ButtonActive
                   : (hovered ? ImGuiCol_ButtonHovered : ImGuiCol_Button));
        dl->AddRectFilled(
            btn_min,
            ImVec2(btn_min.x + btn_w, btn_min.y + widget_h),
            bg,
            ImGui::GetStyle().FrameRounding);

        const float cx = btn_min.x + btn_w * 0.5f;
        const float cy = btn_min.y + widget_h * 0.5f;
        constexpr float kArm = 7.0f;
        const ImU32 chevron = IM_COL32(235, 238, 245, 255);
        dl->AddLine(ImVec2(cx + 3.0f, cy - kArm), ImVec2(cx - 5.0f, cy), chevron, 2.4f);
        dl->AddLine(ImVec2(cx - 5.0f, cy), ImVec2(cx + 3.0f, cy + kArm), chevron, 2.4f);
    }
    ImGui::SameLine();

    const float avail_w = ImGui::GetContentRegionAvail().x;
    const float input_w = std::max(120.0f, avail_w - spinner_area_w - spacing);

    // Display-only URL field: ImGui InputText keeps an internal edit buffer that
    // overwrote OSK keystrokes. The OSK owns editing while url_focused_.
    {
        const ImVec2 field_min = ImGui::GetCursorScreenPos();
        if (ImGui::InvisibleButton("##UrlInput", ImVec2(input_w, widget_h))) {
            url_focused_ = true;
            if (std::strcmp(url_buffer_, "Home") == 0) {
                url_buffer_[0] = '\0';
            }
            setOSKVisible(true);
        }
        const bool hovered = ImGui::IsItemHovered();
        const bool editing = url_focused_ && osk_visible_;
        ImDrawList* dl = ImGui::GetWindowDrawList();
        const ImU32 bg = ImGui::GetColorU32(
            editing ? ImGuiCol_FrameBgActive
                    : (hovered ? ImGuiCol_FrameBgHovered : ImGuiCol_FrameBg));
        dl->AddRectFilled(
            field_min,
            ImVec2(field_min.x + input_w, field_min.y + widget_h),
            bg,
            ImGui::GetStyle().FrameRounding);
        if (editing) {
            dl->AddRect(
                field_min,
                ImVec2(field_min.x + input_w, field_min.y + widget_h),
                IM_COL32(90, 200, 255, 255),
                ImGui::GetStyle().FrameRounding,
                0,
                1.5f);
        }
        const ImVec2 text_pos(
            field_min.x + ImGui::GetStyle().FramePadding.x,
            field_min.y + (widget_h - ImGui::GetTextLineHeight()) * 0.5f);
        const ImVec2 clip_max(field_min.x + input_w - 4.0f, field_min.y + widget_h);
        dl->PushClipRect(field_min, clip_max, true);
        dl->AddText(text_pos, ImGui::GetColorU32(ImGuiCol_Text), url_buffer_);
        dl->PopClipRect();
    }

    // Reserved slot keeps URL width stable; draw spinner only while loading
    ImGui::SameLine();
    const ImVec2 slot = ImGui::GetCursorScreenPos();
    if (is_loading_) {
        const ImVec2 center(slot.x + spinner_area_w * 0.5f, slot.y + widget_h * 0.5f);
        constexpr float kRadius = 7.0f;
        constexpr float kThickness = 2.4f;
        const float t = static_cast<float>(ImGui::GetTime());
        const float a0 = t * 6.5f;
        const float a1 = a0 + 4.2f;  // ~240° arc
        ImDrawList* dl = ImGui::GetWindowDrawList();
        dl->PathClear();
        dl->PathArcTo(center, kRadius, a0, a1, 18);
        dl->PathStroke(IM_COL32(90, 200, 255, 255), kThickness, ImDrawFlags_None);
    }
    ImGui::Dummy(ImVec2(spinner_area_w, widget_h));

    ImGui::End();
}

void UIManager::drawOSK(float cursor_x, float cursor_y, bool left_click_triggered, UIFrameOutput& out) {
    if (!osk_visible_) {
        return;
    }

    const float kOskHeight = computeOskHeight();
    const float osk_top = static_cast<float>(screen_height_) - kOskHeight;

    ImGui::SetNextWindowPos(ImVec2(0.0f, osk_top));
    ImGui::SetNextWindowSize(ImVec2(static_cast<float>(screen_width_), kOskHeight));

    constexpr ImGuiWindowFlags kOskFlags =
        ImGuiWindowFlags_NoDecoration |
        ImGuiWindowFlags_NoMove |
        ImGuiWindowFlags_NoResize |
        ImGuiWindowFlags_NoSavedSettings |
        ImGuiWindowFlags_NoFocusOnAppearing;

    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(kOskPad, kOskPad));
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, ImVec2(6.0f, kOskItemSpacingY));
    ImGui::Begin("##OSK", nullptr, kOskFlags);

    const float pad_x = ImGui::GetStyle().WindowPadding.x;
    const float sp_x = ImGui::GetStyle().ItemSpacing.x;
    const float usable_w = static_cast<float>(screen_width_) - pad_x * 2.0f;
    const float key_h = kOskKeyHeight;
    // Same key width for every letter slot (10-column grid), shorter rows centered.
    const float key_w =
        (usable_w - sp_x * static_cast<float>(kOSKSlotCount - 1)) / static_cast<float>(kOSKSlotCount);

    for (int r = 0; r < kOSKRows; ++r) {
        const int valid_in_row = validKeysInRow(r);
        if (valid_in_row == 0) {
            continue;
        }

        const float row_w =
            key_w * static_cast<float>(valid_in_row) + sp_x * static_cast<float>(valid_in_row - 1);
        const float row_offset = std::max(0.0f, (usable_w - row_w) * 0.5f);
        ImGui::SetCursorPosX(ImGui::GetStyle().WindowPadding.x + row_offset);

        int visual_idx = 0;
        for (int c = 0; c < kOSKMaxCols; ++c) {
            const char* label = getCharKeyLabel(r, c);
            if (!label) {
                continue;
            }
            if (visual_idx > 0) {
                ImGui::SameLine();
            }

            const bool is_focused = (osk_row_ == r && osk_col_ == visual_idx);
            if (is_focused) {
                ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.56f, 0.85f, 1.0f));
                ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.82f, 0.20f, 1.0f));
                ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);
            }

            std::string btn_id =
                std::string(label) + "##osk_" + std::to_string(r) + "_" + std::to_string(visual_idx);
            if (ImGui::Button(btn_id.c_str(), ImVec2(key_w, key_h))) {
                osk_row_ = r;
                osk_col_ = visual_idx;
                emitKeyForCell(r, visual_idx, out);
            }

            if (is_focused) {
                ImGui::PopStyleVar();
                ImGui::PopStyleColor(2);
            }
            ++visual_idx;
        }
    }

    // Special row unit widths: SPACE is double-wide for easier targeting.
    // Units: SHIFT1 LANG1 SPACE2 Á1 CLEAR1 DEL1 ENTER1 = 8
    constexpr float kSpecUnits[] = {1.0f, 1.0f, 2.0f, 1.0f, 1.0f, 1.0f, 1.0f};
    constexpr float kSpecUnitTotal = 8.0f;
    const float unit_w =
        (usable_w - sp_x * static_cast<float>(kSpecialKeyCount - 1)) / kSpecUnitTotal;
    const float spec_h = std::max(36.0f, key_h + kOskItemSpacingY);

    for (int i = 0; i < kSpecialKeyCount; ++i) {
        if (i > 0) {
            ImGui::SameLine();
        }
        const bool is_focused = (osk_row_ == kOSKRows && osk_col_ == i);
        const bool shift_on = (i == static_cast<int>(OSKSpecialKey::Shift) && shift_active_);
        const bool accents_on = (i == static_cast<int>(OSKSpecialKey::Accents) && accents_page_);

        if (is_focused) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.14f, 0.56f, 0.85f, 1.0f));
            ImGui::PushStyleColor(ImGuiCol_Border, ImVec4(1.0f, 0.82f, 0.20f, 1.0f));
            ImGui::PushStyleVar(ImGuiStyleVar_FrameBorderSize, 2.0f);
        } else if (shift_on || accents_on) {
            ImGui::PushStyleColor(ImGuiCol_Button, ImVec4(0.28f, 0.52f, 0.25f, 1.0f));
        }

        const char* label = "SHIFT";
        switch (static_cast<OSKSpecialKey>(i)) {
            case OSKSpecialKey::Shift:
                label = "SHIFT";
                break;
            case OSKSpecialKey::Lang:
                label = languageCode();
                break;
            case OSKSpecialKey::Space:
                label = "SPACE";
                break;
            case OSKSpecialKey::Accents:
                label = accents_page_ ? "ABC" : "ÁÜ";
                break;
            case OSKSpecialKey::Clear:
                label = "CLEAR";
                break;
            case OSKSpecialKey::Backspace:
                label = "DEL";
                break;
            case OSKSpecialKey::Go:
                label = "ENTER";
                break;
        }

        const float btn_w = unit_w * kSpecUnits[i];
        std::string spec_id = std::string(label) + "##osk_spec_" + std::to_string(i);
        if (ImGui::Button(spec_id.c_str(), ImVec2(btn_w, spec_h))) {
            osk_row_ = kOSKRows;
            osk_col_ = i;
            emitKeyForCell(kOSKRows, i, out);
        }

        if (is_focused) {
            ImGui::PopStyleVar();
            ImGui::PopStyleColor(2);
        } else if (shift_on || accents_on) {
            ImGui::PopStyleColor(1);
        }
    }

    (void)cursor_x;
    (void)cursor_y;
    (void)left_click_triggered;

    ImGui::End();
    ImGui::PopStyleVar(2);
}

UIFrameOutput UIManager::render(
    float cursor_x,
    float cursor_y,
    bool left_click_triggered,
    bool is_scrolling) {
    (void)is_scrolling;
    UIFrameOutput out;
    out.top_bar_visible = top_bar_visible_;
    out.osk_visible = osk_visible_;

    if (!initialized_) {
        return out;
    }

    (void)left_click_triggered;  // Applied in beginFrame() for correct click edges.
    drawTopBar(out);
    drawOSK(cursor_x, cursor_y, left_click_triggered, out);

    ImGui::Render();
    ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());

    if (pending_navigate_) {
        out.navigate_requested = true;
        out.target_url = pending_navigate_url_;
        pending_navigate_url_.clear();
        pending_navigate_ = false;
    }
    if (pending_reload_) {
        out.reload_requested = true;
        pending_reload_ = false;
    }
    if (pending_back_) {
        out.back_requested = true;
        pending_back_ = false;
    }
    if (!pending_osk_events_.empty()) {
        out.osk_events.insert(
            out.osk_events.end(),
            pending_osk_events_.begin(),
            pending_osk_events_.end());
        pending_osk_events_.clear();
    }

    return out;
}

}  // namespace bitcompass