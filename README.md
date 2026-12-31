![icon](./data/icons/bitcompass.png)
# BitCompass

A lean, gamepad-controllable, custom, embedded-style web browser built for the GamerCard console. Powered by C++ with SDL2, OpenGL ES 2.0, ImGui, and WPE WebKit (`libWPEWebKit` 1.1 or 2.0 + `wpebackend-fdo`).

## Build Dependencies

Install the core development libraries on Debian / Ubuntu:

```bash
sudo apt-get install -y \
  build-essential \
  cmake \
  pkg-config \
  libsdl2-dev \
  libsdl2-image-dev \
  libgles2-mesa-dev \
  libegl1-mesa-dev \
  libwayland-dev \
  libglib2.0-dev \
  libwpe-1.0-dev \
  libwpebackend-fdo-1.0-dev \
  libxkbcommon-dev
```

WPE WebKit (pick the package for your Debian release):

- **Debian 12 (bookworm):** `libwpewebkit-1.1-dev`
- **Debian 13 (trixie):** `libwpewebkit-2.0-dev`

CMake detects `wpe-webkit-2.0` first, then falls back to `wpe-webkit-1.1`.

## Runtime Dependencies
- OpenGL ES 2.0 / 3.x driver (such as Mesa `llvmpipe` or hardware/VM GPU drivers)
- WPE WebKit helper binaries (`WPEWebProcess`, `WPENetworkProcess`) and `libWPEBackend-fdo`

## Build
```bash
mkdir -p build && cd build
cmake ..
cmake --build . -j"$(nproc)"
```

## Install (system-wide)

Installs the binary to `/usr/local/bin` (or `$PREFIX/bin`), the desktop entry to `/usr/share/applications/bitcompass.desktop`, and the app icon to `/usr/share/icons/hicolor/scalable/apps/bitcompass.png`:

```bash
cd ~/bitcompass/build
cmake ..
cmake --build . -j"$(nproc)"
sudo cmake --install .
sudo gtk-update-icon-cache -f /usr/share/icons/hicolor
```

Sources under `data/`:
- `data/bitcompass.desktop.in` → configured to `build/bitcompass.desktop`, then installed to `/usr/share/applications/`
- `data/icons/bitcompass.png` → runtime window icon and FreeDesktop theme icon

After install you can launch from the labwc/MATE menu as **BitCompass**, or from a terminal:

```bash
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 bitcompass
```

Uninstall (manual):

```bash
sudo rm -f /usr/local/bin/bitcompass \
  /usr/share/applications/bitcompass.desktop \
  /usr/share/icons/hicolor/scalable/apps/bitcompass.png
sudo gtk-update-icon-cache -f /usr/share/icons/hicolor
```

## Run

### Standard Run
```bash
cd ~/bitcompass/build
WEBKIT_DISABLE_SANDBOX_THIS_IS_DANGEROUS=1 ./bitcompass
```

### UI / Input Test Mode (Bypassing WebKitWebView)

On virtualized aarch64 environments (such as VMware SVGA3D) where WebKitWebView instantiation can fault inside libWPEWebKit, set BITCOMPASS_DISABLE_WEBVIEW=1 to run the window, UI, cursor, and input loop without creating the WebView:

```bash
cd ~/bitcompass/build
BITCOMPASS_DISABLE_WEBVIEW=1 ./bitcompass
```
