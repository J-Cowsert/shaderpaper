cmake_minimum_required(VERSION 3.20)
project(shaderpaper LANGUAGES C CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(PkgConfig REQUIRED)
pkg_check_modules(WAYLAND_CLIENT REQUIRED wayland-client)
pkg_check_modules(WAYLAND_EGL REQUIRED wayland-egl)
pkg_check_modules(EGL REQUIRED egl)
pkg_check_modules(GLESV2 REQUIRED glesv2)

find_program(WAYLAND_SCANNER wayland-scanner REQUIRED)

# Generate layer-shell protocol sources
set(PROTO_XML ${CMAKE_SOURCE_DIR}/protocols/wlr-layer-shell-unstable-v1.xml)
set(PROTO_HEADER ${CMAKE_BINARY_DIR}/wlr-layer-shell-unstable-v1-client-protocol.h)
set(PROTO_SOURCE ${CMAKE_BINARY_DIR}/wlr-layer-shell-unstable-v1-protocol.c)

add_custom_command(
    OUTPUT ${PROTO_HEADER}
    COMMAND ${WAYLAND_SCANNER} client-header ${PROTO_XML} ${PROTO_HEADER}
    DEPENDS ${PROTO_XML}
)

add_custom_command(
    OUTPUT ${PROTO_SOURCE}
    COMMAND ${WAYLAND_SCANNER} private-code ${PROTO_XML} ${PROTO_SOURCE}
    DEPENDS ${PROTO_XML}
)

# Generate xdg-shell protocol sources (needed by layer-shell)
pkg_get_variable(WAYLAND_PROTOCOLS_DIR wayland-protocols pkgdatadir)
set(XDG_SHELL_XML ${WAYLAND_PROTOCOLS_DIR}/stable/xdg-shell/xdg-shell.xml)
set(XDG_HEADER ${CMAKE_BINARY_DIR}/xdg-shell-client-protocol.h)
set(XDG_SOURCE ${CMAKE_BINARY_DIR}/xdg-shell-protocol.c)

add_custom_command(
    OUTPUT ${XDG_HEADER}
    COMMAND ${WAYLAND_SCANNER} client-header ${XDG_SHELL_XML} ${XDG_HEADER}
    DEPENDS ${XDG_SHELL_XML}
)

add_custom_command(
    OUTPUT ${XDG_SOURCE}
    COMMAND ${WAYLAND_SCANNER} private-code ${XDG_SHELL_XML} ${XDG_SOURCE}
    DEPENDS ${XDG_SHELL_XML}
)

add_executable(shaderpaper
    src/main.cpp
    src/Compositor.cpp
    src/Output.cpp
    src/LayerSurface.cpp
    src/Renderer.cpp
    src/Shader.cpp
    src/ShaderProgram.cpp
    src/Config.cpp
    src/IPC.cpp
    ${PROTO_SOURCE}
    ${PROTO_HEADER}
    ${XDG_SOURCE}
    ${XDG_HEADER}
)

target_include_directories(shaderpaper PRIVATE
    ${CMAKE_BINARY_DIR}
    ${WAYLAND_CLIENT_INCLUDE_DIRS}
    ${WAYLAND_EGL_INCLUDE_DIRS}
    ${EGL_INCLUDE_DIRS}
    ${GLESV2_INCLUDE_DIRS}
)

target_link_libraries(shaderpaper PRIVATE
    ${WAYLAND_CLIENT_LIBRARIES}
    ${WAYLAND_EGL_LIBRARIES}
    ${EGL_LIBRARIES}
    ${GLESV2_LIBRARIES}
)

install(TARGETS shaderpaper DESTINATION bin)
install(PROGRAMS shaderpaperctl DESTINATION bin)
install(DIRECTORY shaders/ DESTINATION share/shaderpaper/shaders)
install(FILES config/shaderpaper.conf.example DESTINATION share/shaderpaper)
install(FILES systemd/shaderpaper.service DESTINATION lib/systemd/user)
