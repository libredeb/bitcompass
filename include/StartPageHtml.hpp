#pragma once

namespace bitcompass {

// Internal start page shown instead of jumping straight into DuckDuckGo.
// Loaded via webkit_web_view_load_html (file:// is blocked on purpose).
inline constexpr const char* kHomeInternalUrl = "bitcompass://home";

inline constexpr const char* kShortcutDuckDuckGoLiteUrl =
    "https://lite.duckduckgo.com/lite/";
inline constexpr const char* kShortcutGamerCardUrl =
    "https://grantsinclair.com/gamercard";
inline constexpr const char* kShortcutPico8Url =
    "https://www.lexaloffle.com/pico-8.php?#getpico8";
inline constexpr const char* kShortcutWikipediaUrl = "https://www.wikipedia.org/";

// Compact dark launcher tuned for 720×720 / gamepad cursor. Keep this HTML tiny:
// no external assets, no JS frameworks — every byte competes with the 512 MB budget.
inline constexpr const char* kStartPageHtml = R"HTML(<!DOCTYPE html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width,initial-scale=1,maximum-scale=1,user-scalable=no">
<meta name="color-scheme" content="dark">
<title>BitCompass</title>
<style>
html,body{margin:0;height:100%;background:#0b1218;color:#e8eef5;
font-family:DejaVu Sans,FreeSans,sans-serif;-webkit-tap-highlight-color:transparent}
body{display:flex;align-items:center;justify-content:center}
.grid{display:grid;grid-template-columns:repeat(2,1fr);gap:28px 36px;padding:24px;max-width:640px;width:100%;box-sizing:border-box}
a.tile{display:flex;flex-direction:column;align-items:center;justify-content:flex-start;
text-decoration:none;color:inherit;outline:none;-webkit-user-select:none;user-select:none}
a.tile:focus .icon,a.tile:hover .icon{border-color:#3dd6c6;box-shadow:0 0 0 2px rgba(61,214,198,.25)}
.icon{position:relative;width:112px;height:112px;border-radius:18px;border:2px solid #1e3a42;
display:flex;align-items:center;justify-content:center;background:#102028;overflow:hidden}
.badge{position:absolute;right:8px;bottom:8px;width:22px;height:22px;border-radius:50%;
background:#0b1218;border:1px solid #2a4a52;display:flex;align-items:center;justify-content:center}
.badge svg{width:13px;height:13px;fill:#7eb8c4}
label{margin-top:12px;font-size:15px;font-weight:600;letter-spacing:.01em;text-align:center;max-width:140px;line-height:1.25}
.mark{font-weight:800;line-height:1;color:#0b1218}
.ddg{background:#de5833}.ddg .mark{font-size:42px;color:#fff}
.gc{background:#0a0a0a}.gc .mark{font-size:34px;color:#d4af37;letter-spacing:-1px}
.p8{background:#1d2b53}.p8 .mark{font-size:36px;color:#ff77a8}
.wiki{background:#f4f4f4}.wiki .mark{font-size:56px;font-family:Georgia,"Times New Roman",serif;color:#000}
@media(min-width:600px){
.grid{grid-template-columns:repeat(4,1fr);gap:20px 16px}
.icon{width:100px;height:100px}
label{font-size:13px;max-width:120px}
}
</style>
</head>
<body>
<nav class="grid" aria-label="Shortcuts">
<a class="tile" href="https://lite.duckduckgo.com/lite/">
<span class="icon ddg"><span class="mark">D</span>
<span class="badge"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm-1 17.93c-3.95-.49-7-3.85-7-7.93 0-.62.08-1.21.21-1.79L9 15v1c0 1.1.9 2 2 2v1.93zm6.9-2.54c-.26-.81-1-1.39-1.9-1.39h-1v-3c0-.55-.45-1-1-1H8v-2h2c.55 0 1-.45 1-1V7h2c1.1 0 2-.9 2-2v-.41c2.93 1.19 5 4.06 5 7.41 0 2.08-.8 3.97-2.1 5.39z"/></svg></span></span>
<label>DuckDuckGo Lite</label>
</a>
<a class="tile" href="https://grantsinclair.com/gamercard">
<span class="icon gc"><span class="mark">GC</span>
<span class="badge"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm-1 17.93c-3.95-.49-7-3.85-7-7.93 0-.62.08-1.21.21-1.79L9 15v1c0 1.1.9 2 2 2v1.93zm6.9-2.54c-.26-.81-1-1.39-1.9-1.39h-1v-3c0-.55-.45-1-1-1H8v-2h2c.55 0 1-.45 1-1V7h2c1.1 0 2-.9 2-2v-.41c2.93 1.19 5 4.06 5 7.41 0 2.08-.8 3.97-2.1 5.39z"/></svg></span></span>
<label>GamerCard</label>
</a>
<a class="tile" href="https://www.lexaloffle.com/pico-8.php?#getpico8">
<span class="icon p8"><span class="mark">P8</span>
<span class="badge"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm-1 17.93c-3.95-.49-7-3.85-7-7.93 0-.62.08-1.21.21-1.79L9 15v1c0 1.1.9 2 2 2v1.93zm6.9-2.54c-.26-.81-1-1.39-1.9-1.39h-1v-3c0-.55-.45-1-1-1H8v-2h2c.55 0 1-.45 1-1V7h2c1.1 0 2-.9 2-2v-.41c2.93 1.19 5 4.06 5 7.41 0 2.08-.8 3.97-2.1 5.39z"/></svg></span></span>
<label>PICO-8</label>
</a>
<a class="tile" href="https://www.wikipedia.org/">
<span class="icon wiki"><span class="mark">W</span>
<span class="badge"><svg viewBox="0 0 24 24" aria-hidden="true"><path d="M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm-1 17.93c-3.95-.49-7-3.85-7-7.93 0-.62.08-1.21.21-1.79L9 15v1c0 1.1.9 2 2 2v1.93zm6.9-2.54c-.26-.81-1-1.39-1.9-1.39h-1v-3c0-.55-.45-1-1-1H8v-2h2c.55 0 1-.45 1-1V7h2c1.1 0 2-.9 2-2v-.41c2.93 1.19 5 4.06 5 7.41 0 2.08-.8 3.97-2.1 5.39z"/></svg></span></span>
<label>Wikipedia</label>
</a>
</nav>
</body>
</html>
)HTML";

}  // namespace bitcompass
