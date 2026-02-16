#pragma once

#include <wayland-client.h>
#include <wayland-egl.h>
#include <EGL/egl.h>

class LayerSurface;

class Renderer {
public:
    Renderer();
    ~Renderer();

    bool init(wl_display* display);

    EGLDisplay eglDisplay() const { return m_eglDisplay; }
    EGLContext eglContext() const { return m_eglContext; }

    EGLSurface createEGLSurface(wl_egl_window* window);
    bool makeCurrent(LayerSurface* surface);
    void swapBuffers(LayerSurface* surface);

    // Fullscreen quad rendering
    void initQuad();
    void drawQuad();

private:
    EGLDisplay m_eglDisplay = EGL_NO_DISPLAY;
    EGLContext m_eglContext = EGL_NO_CONTEXT;
    EGLConfig m_eglConfig = nullptr;

    unsigned int m_quadVAO = 0;
    unsigned int m_quadVBO = 0;
};
