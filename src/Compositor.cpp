#include "Compositor.hpp"
#include "Output.hpp"
#include "Renderer.hpp"
#include "Config.hpp"
#include "ShaderProgram.hpp"
#include "LayerSurface.hpp"

#include <cstring>
#include <cstdio>
#include <algorithm>
#include <poll.h>
#include <unistd.h>
#include <chrono>

static const wl_registry_listener registryListener = {
    .global = Compositor::registryGlobal,
    .global_remove = Compositor::registryGlobalRemove,
};

Compositor::Compositor() = default;

Compositor::~Compositor() {
    m_outputs.clear();
    m_renderer.reset();

    if (m_layerShell) zwlr_layer_shell_v1_destroy(m_layerShell);
    if (m_compositor) wl_compositor_destroy(m_compositor);
    if (m_registry) wl_registry_destroy(m_registry);
    if (m_display) wl_display_disconnect(m_display);
}

bool Compositor::connect() {
    m_display = wl_display_connect(nullptr);
    if (!m_display) {
        fprintf(stderr, "Failed to connect to Wayland display\n");
        return false;
    }

    m_registry = wl_display_get_registry(m_display);
    wl_registry_add_listener(m_registry, &registryListener, this);

    // Round-trip to get globals
    wl_display_roundtrip(m_display);

    if (!m_compositor) {
        fprintf(stderr, "Failed to bind wl_compositor\n");
        return false;
    }

    if (!m_layerShell) {
        fprintf(stderr, "Failed to bind zwlr_layer_shell_v1 - is your compositor wlroots-based?\n");
        return false;
    }

    // Initialize EGL
    m_renderer = std::make_unique<Renderer>();
    if (!m_renderer->init(m_display)) {
        fprintf(stderr, "Failed to initialize EGL renderer\n");
        return false;
    }

    // Second round-trip to get output info
    wl_display_roundtrip(m_display);

    // Create layer surfaces for all outputs
    for (auto& output : m_outputs) {
        output->createLayerSurface();
    }

    // Commit and round-trip to get configure events
    wl_display_roundtrip(m_display);

    return true;
}

void Compositor::run() {
    m_running = true;

    struct pollfd fds[1];
    fds[0].fd = wl_display_get_fd(m_display);
    fds[0].events = POLLIN;

    using Clock = std::chrono::steady_clock;
    auto nextFrame = Clock::now();

    while (m_running) {
        // Flush outgoing requests
        while (wl_display_prepare_read(m_display) != 0)
            wl_display_dispatch_pending(m_display);

        wl_display_flush(m_display);

        // Calculate how long until the next frame is due
        int timeout_ms;
        if (m_paused) {
            timeout_ms = 100;
        } else {
            auto now = Clock::now();
            auto remaining = std::chrono::duration<double, std::milli>(nextFrame - now).count();
            timeout_ms = remaining > 0 ? static_cast<int>(remaining) : 0;
        }

        int ret = poll(fds, 1, timeout_ms);

        if (ret > 0) {
            wl_display_read_events(m_display);
            wl_display_dispatch_pending(m_display);
        } else {
            wl_display_cancel_read(m_display);
        }

        if (wl_display_get_error(m_display) != 0)
            break;

        if (m_tickCallback)
            m_tickCallback();

        if (m_paused)
            continue;

        // Only render when the next frame time has arrived
        auto now = Clock::now();
        if (now < nextFrame)
            continue;

        // Schedule next frame from the target time, not from now,
        // to avoid drift accumulation
        auto frameInterval = std::chrono::duration_cast<Clock::duration>(
            std::chrono::duration<double>(1.0 / m_targetFps));
        nextFrame += frameInterval;

        // If we fell behind, don't try to catch up — just reset
        if (nextFrame < now)
            nextFrame = now + frameInterval;

        // Render all outputs that have a frame callback ready
        int rendered = 0;
        for (auto& output : m_outputs) {
            if (output->layerSurface() && output->needsFrame()) {
                output->render();
                rendered++;
            }
        }
        (void)rendered;
    }
}

void Compositor::stop() {
    m_running = false;
}

void Compositor::addOutput(uint32_t name, wl_output* wlOutput) {
    auto output = std::make_unique<Output>(this, name, wlOutput);
    m_outputs.push_back(std::move(output));
}

void Compositor::removeOutput(uint32_t name) {
    auto it = std::find_if(m_outputs.begin(), m_outputs.end(),
        [name](const std::unique_ptr<Output>& o) { return o->name() == name; });
    if (it != m_outputs.end()) {
        fprintf(stderr, "Output disconnected: %s\n", (*it)->outputName().c_str());
        (*it)->setDisconnected();
    }
}

void Compositor::outputReady(Output* output) {
    if (!m_renderer)
        return;

    // Check if a disconnected output with the same name exists (zombie from DPMS off)
    for (auto it = m_outputs.begin(); it != m_outputs.end(); ++it) {
        if (it->get() != output &&
            (*it)->isDisconnected() &&
            (*it)->outputName() == output->outputName()) {
            // Transfer the shader program from the zombie
            auto shader = (*it)->takeShaderProgram();
            if (shader)
                output->setShaderProgram(std::move(shader));
            // Remove the zombie
            m_outputs.erase(it);
            break;
        }
    }

    // Create layer surface for the new/reconnected output
    output->createLayerSurface();

    // If no shader was inherited from a zombie, apply from config
    if (!output->shaderProgram())
        applyConfigForOutput(output);

    fprintf(stderr, "Output ready: %s\n", output->outputName().c_str());
}

void Compositor::applyConfigForOutput(Output* output) {
    if (!m_config)
        return;
    const auto* mc = m_config->findMonitor(output->outputName());
    if (!mc)
        return;

    auto program = std::make_unique<ShaderProgram>(m_renderer.get());
    if (mc->mode == "raw") {
        auto colon = mc->shaderPath.find(':');
        if (colon != std::string::npos)
            program->loadRaw(mc->shaderPath.substr(0, colon), mc->shaderPath.substr(colon + 1));
        else
            program->loadRaw("", mc->shaderPath);
    } else {
        program->loadShadertoy(mc->shaderPath);
    }
    output->setShaderProgram(std::move(program));
}

void Compositor::registryGlobal(void* data, wl_registry* registry,
                                uint32_t name, const char* interface, uint32_t version) {
    auto* self = static_cast<Compositor*>(data);

    if (strcmp(interface, wl_compositor_interface.name) == 0) {
        self->m_compositor = static_cast<wl_compositor*>(
            wl_registry_bind(registry, name, &wl_compositor_interface, 4));
    } else if (strcmp(interface, zwlr_layer_shell_v1_interface.name) == 0) {
        self->m_layerShell = static_cast<zwlr_layer_shell_v1*>(
            wl_registry_bind(registry, name, &zwlr_layer_shell_v1_interface, 1));
    } else if (strcmp(interface, wl_output_interface.name) == 0) {
        auto* wlOutput = static_cast<wl_output*>(
            wl_registry_bind(registry, name, &wl_output_interface, 4));
        self->addOutput(name, wlOutput);
    }
}

void Compositor::registryGlobalRemove(void* data, wl_registry* registry, uint32_t name) {
    auto* self = static_cast<Compositor*>(data);
    self->removeOutput(name);
}
