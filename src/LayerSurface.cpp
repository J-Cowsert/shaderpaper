#include "LayerSurface.hpp"
#include "Compositor.hpp"
#include "Output.hpp"
#include "Renderer.hpp"

#include <cstdio>

static const zwlr_layer_surface_v1_listener layerSurfaceListener = {
    .configure = LayerSurface::layerSurfaceConfigure,
    .closed = LayerSurface::layerSurfaceClosed,
};

static const wl_callback_listener frameListener = {
    .done = LayerSurface::frameCallback,
};

LayerSurface::LayerSurface(Compositor* compositor, Output* output)
    : m_compositor(compositor), m_output(output) {}

LayerSurface::~LayerSurface() {
    if (m_frameCallback) wl_callback_destroy(m_frameCallback);
    if (m_eglSurface != EGL_NO_SURFACE) {
        eglDestroySurface(m_compositor->renderer()->eglDisplay(), m_eglSurface);
    }
    if (m_eglWindow) wl_egl_window_destroy(m_eglWindow);
    if (m_layerSurface) zwlr_layer_surface_v1_destroy(m_layerSurface);
    if (m_surface) wl_surface_destroy(m_surface);
}

bool LayerSurface::create() {
    m_surface = wl_compositor_create_surface(m_compositor->compositor());
    if (!m_surface) {
        fprintf(stderr, "Failed to create wl_surface\n");
        return false;
    }

    m_layerSurface = zwlr_layer_shell_v1_get_layer_surface(
        m_compositor->layerShell(), m_surface, m_output->wlOutput(),
        ZWLR_LAYER_SHELL_V1_LAYER_BACKGROUND, "shaderpaper");

    if (!m_layerSurface) {
        fprintf(stderr, "Failed to create layer surface\n");
        return false;
    }

    zwlr_layer_surface_v1_set_size(m_layerSurface, 0, 0);
    zwlr_layer_surface_v1_set_anchor(m_layerSurface,
        ZWLR_LAYER_SURFACE_V1_ANCHOR_TOP | ZWLR_LAYER_SURFACE_V1_ANCHOR_BOTTOM |
        ZWLR_LAYER_SURFACE_V1_ANCHOR_LEFT | ZWLR_LAYER_SURFACE_V1_ANCHOR_RIGHT);
    zwlr_layer_surface_v1_set_exclusive_zone(m_layerSurface, -1);

    zwlr_layer_surface_v1_add_listener(m_layerSurface, &layerSurfaceListener, this);

    wl_surface_commit(m_surface);

    return true;
}

void LayerSurface::requestFrame() {
    if (m_frameCallback)
        return;

    m_frameCallback = wl_surface_frame(m_surface);
    wl_callback_add_listener(m_frameCallback, &frameListener, this);
    wl_surface_commit(m_surface);
}

void LayerSurface::layerSurfaceConfigure(void* data,
    zwlr_layer_surface_v1* surface, uint32_t serial,
    uint32_t width, uint32_t height) {
    auto* self = static_cast<LayerSurface*>(data);

    zwlr_layer_surface_v1_ack_configure(surface, serial);

    if (width > 0 && height > 0)
        self->m_output->setSize(width, height);

    if (!self->m_eglWindow) {
        self->m_eglWindow = wl_egl_window_create(self->m_surface,
            self->m_output->width(), self->m_output->height());

        auto* renderer = self->m_compositor->renderer();
        self->m_eglSurface = renderer->createEGLSurface(self->m_eglWindow);
    } else {
        wl_egl_window_resize(self->m_eglWindow,
            self->m_output->width(), self->m_output->height(), 0, 0);
    }

    self->m_configured = true;
    self->m_output->setNeedsFrame(true);
}

void LayerSurface::layerSurfaceClosed(void* data, zwlr_layer_surface_v1*) {
    auto* self = static_cast<LayerSurface*>(data);
    self->m_output->destroyLayerSurface();
}

void LayerSurface::frameCallback(void* data, wl_callback* callback, uint32_t) {
    auto* self = static_cast<LayerSurface*>(data);
    if (self->m_frameCallback) {
        wl_callback_destroy(self->m_frameCallback);
        self->m_frameCallback = nullptr;
    }
    self->m_output->setNeedsFrame(true);
}
