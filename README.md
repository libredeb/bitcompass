![icon](./data/icons/bitcompass.png)
# BitCompass

A lean, gamepad-controllable, custom, embedded-style web browser built for the GamerCard console. Powered by C++ with SDL2, OpenGL ES 2.0, ImGui, and WPE WebKit (`libWPEWebKit-1.1` + `wpebackend-fdo`).

## Build Dependencies

Install the core development libraries on Debian / Ubuntu:

```bash
sudo apt-get install -y \
  build-essential \
  cmake \
  pkg-config \
  libsdl2-dev \
  libgles2-mesa-dev \
  libegl1-mesa-dev \
  libwayland-dev \
  libglib2.0-dev \
  libwpe-1.0-dev \
  libwpebackend-fdo-1.0-dev \
  libwpewebkit-1.1-dev
```

## Runtime Dependencies
- OpenGL ES 2.0 / 3.x driver (such as Mesa `llvmpipe` or hardware/VM GPU drivers)
- WPE WebKit helper binaries (`WPEWebProcess`, `WPENetworkProcess`) and `libWPEBackend-fdo`

## Build
```bash
mkdir -p build && cd build
cmake ..
cmake --build . -j"$(nproc)"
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
