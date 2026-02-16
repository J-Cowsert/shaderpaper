#pragma once

#include <wayland-client.h>
#include <wayland-egl.h>
#include <EGL/egl.h>
#define namespace namespace_
extern "C" {
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
}
#undef namespace

class Compositor;
class Output;

class LayerSurface {
public:
    LayerSurface(Compositor* compositor, Output* output);
    ~LayerSurface();

    bool create();
    void requestFrame();

    wl_surface* surface() const { return m_surface; }
    wl_egl_window* eglWindow() const { return m_eglWindow; }
    EGLSurface eglSurface() const { return m_eglSurface; }
    void setEGLSurface(EGLSurface surf) { m_eglSurface = surf; }

    bool configured() const { return m_configured; }

    // Wayland listener callbacks (must be public for C struct init)
    static void layerSurfaceConfigure(void* data,
        zwlr_layer_surface_v1* surface, uint32_t serial,
        uint32_t width, uint32_t height);
    static void layerSurfaceClosed(void* data, zwlr_layer_surface_v1* surface);
    static void frameCallback(void* data, wl_callback* callback, uint32_t time);

private:
    Compositor* m_compositor;
    Output* m_output;

    wl_surface* m_surface = nullptr;
    zwlr_layer_surface_v1* m_layerSurface = nullptr;
    wl_egl_window* m_eglWindow = nullptr;
    EGLSurface m_eglSurface = EGL_NO_SURFACE;
    wl_callback* m_frameCallback = nullptr;
    bool m_configured = false;
};
