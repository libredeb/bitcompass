cmake_minimum_required(VERSION 3.16)
project(BitCompass VERSION 0.1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(SDL2 REQUIRED sdl2)
pkg_check_modules(SDL2_IMAGE REQUIRED SDL2_image)
pkg_check_modules(GLES2 REQUIRED glesv2)
pkg_check_modules(EGL REQUIRED egl)
# Debian 13+ ships wpe-webkit-2.0; Debian 12 ships wpe-webkit-1.1.
pkg_check_modules(WPEWEBKIT wpe-webkit-2.0)
if(WPEWEBKIT_FOUND)
    set(BITCOMPASS_WPE_API_2 TRUE)
    message(STATUS "Using WPE WebKit API 2.0 (${WPEWEBKIT_VERSION})")
else()
    pkg_check_modules(WPEWEBKIT REQUIRED wpe-webkit-1.1)
    set(BITCOMPASS_WPE_API_2 FALSE)
    message(STATUS "Using WPE WebKit API 1.1 (${WPEWEBKIT_VERSION})")
endif()
pkg_check_modules(WPEFDO REQUIRED wpebackend-fdo-1.0)
pkg_check_modules(WPE REQUIRED wpe-1.0)
pkg_check_modules(WAYLAND_SERVER REQUIRED wayland-server)
pkg_check_modules(GLIB REQUIRED glib-2.0)
pkg_check_modules(XKBCOMMON REQUIRED xkbcommon)

set(BITCOMPASS_ICON_FILE "${CMAKE_SOURCE_DIR}/data/icons/bitcompass.png")

set(IMGUI_DIR "${CMAKE_CURRENT_SOURCE_DIR}/third_party/imgui")

set(IMGUI_SOURCES
    "${IMGUI_DIR}/imgui.cpp"
    "${IMGUI_DIR}/imgui_draw.cpp"
    "${IMGUI_DIR}/imgui_tables.cpp"
    "${IMGUI_DIR}/imgui_widgets.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_sdl2.cpp"
    "${IMGUI_DIR}/backends/imgui_impl_opengl3.cpp"
)

set(BITCOMPASS_SOURCES
    "${CMAKE_CURRENT_SOURCE_DIR}/src/main.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/WindowManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/InputManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/CursorRenderer.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/UIManager.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/WebEngine.cpp"
    "${CMAKE_CURRENT_SOURCE_DIR}/src/WebRenderer.cpp"
)

add_executable(bitcompass
    ${BITCOMPASS_SOURCES}
    ${IMGUI_SOURCES}
)

target_compile_definitions(bitcompass PRIVATE
    IMGUI_IMPL_OPENGL_ES2
    BITCOMPASS_ICON_PATH="${BITCOMPASS_ICON_FILE}"
)
if(BITCOMPASS_WPE_API_2)
    target_compile_definitions(bitcompass PRIVATE BITCOMPASS_WPE_API_2=1)
endif()

target_include_directories(bitcompass PRIVATE
    "${CMAKE_CURRENT_SOURCE_DIR}/include"
    "${IMGUI_DIR}"
    "${IMGUI_DIR}/backends"
    ${SDL2_INCLUDE_DIRS}
    ${SDL2_IMAGE_INCLUDE_DIRS}
    ${GLES2_INCLUDE_DIRS}
    ${EGL_INCLUDE_DIRS}
    ${WPEWEBKIT_INCLUDE_DIRS}
    ${WPEFDO_INCLUDE_DIRS}
    ${WPE_INCLUDE_DIRS}
    ${WAYLAND_SERVER_INCLUDE_DIRS}
    ${GLIB_INCLUDE_DIRS}
    ${XKBCOMMON_INCLUDE_DIRS}
)

target_link_directories(bitcompass PRIVATE
    ${SDL2_LIBRARY_DIRS}
    ${SDL2_IMAGE_LIBRARY_DIRS}
    ${GLES2_LIBRARY_DIRS}
    ${EGL_LIBRARY_DIRS}
    ${WPEWEBKIT_LIBRARY_DIRS}
    ${WPEFDO_LIBRARY_DIRS}
    ${WPE_LIBRARY_DIRS}
    ${WAYLAND_SERVER_LIBRARY_DIRS}
    ${GLIB_LIBRARY_DIRS}
    ${XKBCOMMON_LIBRARY_DIRS}
)

target_link_libraries(bitcompass PRIVATE
    ${SDL2_LIBRARIES}
    ${SDL2_IMAGE_LIBRARIES}
    ${GLES2_LIBRARIES}
    ${EGL_LIBRARIES}
    ${WPEWEBKIT_LIBRARIES}
    ${WPEFDO_LIBRARIES}
    ${WPE_LIBRARIES}
    ${WAYLAND_SERVER_LIBRARIES}
    ${GLIB_LIBRARIES}
    ${XKBCOMMON_LIBRARIES}
    m
)

target_compile_options(bitcompass PRIVATE -Wall -Wextra -Wpedantic)

# Desktop entry from data/bitcompass.desktop.in — system install values.
set(BITCOMPASS_DESKTOP_EXEC "bitcompass")
set(BITCOMPASS_DESKTOP_ICON "bitcompass")
configure_file(
    "${CMAKE_SOURCE_DIR}/data/bitcompass.desktop.in"
    "${CMAKE_BINARY_DIR}/bitcompass.desktop"
    @ONLY
)

# Keep a copy next to the binary for devices that run out of build/ without CMAKE_SOURCE_DIR.
add_custom_command(TARGET bitcompass POST_BUILD
    COMMAND ${CMAKE_COMMAND} -E copy_if_different
        "${BITCOMPASS_ICON_FILE}"
        "$<TARGET_FILE_DIR:bitcompass>/bitcompass.png"
    COMMENT "Copy app icon next to bitcompass binary"
)

# System install paths (sudo cmake --install build)
install(TARGETS bitcompass RUNTIME DESTINATION bin)
install(FILES "${CMAKE_BINARY_DIR}/bitcompass.desktop"
        DESTINATION /usr/share/applications/)
install(FILES "${CMAKE_SOURCE_DIR}/data/icons/bitcompass.png"
        DESTINATION /usr/share/icons/hicolor/scalable/apps
        RENAME bitcompass.png)