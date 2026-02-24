#include "Output.hpp"
#include "Compositor.hpp"
#include "LayerSurface.hpp"
#include "Renderer.hpp"
#include "ShaderProgram.hpp"

#include <cstdio>
#include <GLES3/gl3.h>

static const wl_output_listener outputListener = {
    .geometry = Output::outputGeometry,
    .mode = Output::outputMode,
    .done = Output::outputDone,
    .scale = Output::outputScale,
    .name = Output::outputName,
    .description = Output::outputDescription,
};

Output::Output(Compositor* compositor, uint32_t name, wl_output* output)
    : m_compositor(compositor), m_name(name), m_output(output) {
    wl_output_add_listener(m_output, &outputListener, this);
}

Output::~Output() {
    m_layerSurface.reset();
    m_shaderProgram.reset();
    if (m_output) wl_output_destroy(m_output);
}

void Output::createLayerSurface() {
    m_layerSurface = std::make_unique<LayerSurface>(m_compositor, this);
    m_layerSurface->create();
}

void Output::destroyLayerSurface() {
    m_layerSurface.reset();
    m_needsFrame = false;
}

void Output::setDisconnected() {
    destroyLayerSurface();
    if (m_output) {
        wl_output_destroy(m_output);
        m_output = nullptr;
    }
    m_disconnected = true;
}

void Output::setShaderProgram(std::unique_ptr<ShaderProgram> program) {
    m_shaderProgram = std::move(program);
}

std::unique_ptr<ShaderProgram> Output::takeShaderProgram() {
    return std::move(m_shaderProgram);
}

void Output::render() {
    if (!m_layerSurface || !m_shaderProgram || m_width == 0 || m_height == 0)
        return;

    auto* renderer = m_compositor->renderer();
    if (!renderer->makeCurrent(m_layerSurface.get()))
        return;

    glViewport(0, 0, m_width, m_height);

    m_shaderProgram->render(m_width, m_height);

    renderer->swapBuffers(m_layerSurface.get());
    m_needsFrame = false;
    m_layerSurface->requestFrame();
}

void Output::outputGeometry(void*, wl_output*, int32_t, int32_t,
    int32_t, int32_t, int32_t, const char*, const char*, int32_t) {}

void Output::outputMode(void* data, wl_output*, uint32_t flags,
    int32_t width, int32_t height, int32_t refresh) {
    if (!(flags & WL_OUTPUT_MODE_CURRENT))
        return;
    auto* self = static_cast<Output*>(data);
    self->m_width = width;
    self->m_height = height;
    self->m_refreshRate = refresh;
}

void Output::outputDone(void* data, wl_output*) {
    auto* self = static_cast<Output*>(data);
    // If we don't have a layer surface yet and the renderer is ready,
    // this is a hotplugged or DPMS-resumed output — initialize it
    if (!self->m_layerSurface && self->m_compositor->renderer()) {
        self->m_compositor->outputReady(self);
    }
}

void Output::outputScale(void* data, wl_output*, int32_t factor) {
    auto* self = static_cast<Output*>(data);
    self->m_scale = factor;
}

void Output::outputName(void* data, wl_output*, const char* name) {
    auto* self = static_cast<Output*>(data);
    self->m_outputName = name;
    fprintf(stderr, "Output: %s\n", name);
}

void Output::outputDescription(void*, wl_output*, const char*) {}
