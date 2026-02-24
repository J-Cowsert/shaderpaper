#pragma once

#include <wayland-client.h>
#define namespace namespace_
extern "C" {
#include "wlr-layer-shell-unstable-v1-client-protocol.h"
}
#undef namespace

#include <vector>
#include <memory>
#include <functional>

class Output;
class Renderer;
class Config;

class Compositor {
public:
    Compositor();
    ~Compositor();

    bool connect();
    void run();
    void stop();

    wl_display* display() const { return m_display; }
    wl_compositor* compositor() const { return m_compositor; }
    zwlr_layer_shell_v1* layerShell() const { return m_layerShell; }
    Renderer* renderer() const { return m_renderer.get(); }

    void addOutput(uint32_t name, wl_output* output);
    void removeOutput(uint32_t name);
    void outputReady(Output* output);
    void applyConfigForOutput(Output* output);
    const std::vector<std::unique_ptr<Output>>& outputs() const { return m_outputs; }

    void setConfig(Config* config) { m_config = config; }
    Config* config() const { return m_config; }

    bool paused() const { return m_paused; }
    void setPaused(bool p) { m_paused = p; }

    int targetFps() const { return m_targetFps; }
    void setTargetFps(int fps) { m_targetFps = fps; }

    using TickCallback = std::function<void()>;
    void setTickCallback(TickCallback cb) { m_tickCallback = std::move(cb); }

    // Wayland listener callbacks (must be public for C struct init)
    static void registryGlobal(void* data, wl_registry* registry,
                               uint32_t name, const char* interface, uint32_t version);
    static void registryGlobalRemove(void* data, wl_registry* registry, uint32_t name);

private:
    wl_display* m_display = nullptr;
    wl_registry* m_registry = nullptr;
    wl_compositor* m_compositor = nullptr;
    zwlr_layer_shell_v1* m_layerShell = nullptr;

    std::unique_ptr<Renderer> m_renderer;
    std::vector<std::unique_ptr<Output>> m_outputs;
    Config* m_config = nullptr;

    bool m_running = false;
    bool m_paused = false;
    int m_targetFps = 60;
    TickCallback m_tickCallback;
};
