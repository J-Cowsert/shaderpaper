#pragma once

#include <wayland-client.h>
#include <string>
#include <memory>

class Compositor;
class LayerSurface;
class ShaderProgram;

class Output {
public:
    Output(Compositor* compositor, uint32_t name, wl_output* output);
    ~Output();

    uint32_t name() const { return m_name; }
    wl_output* wlOutput() const { return m_output; }
    const std::string& outputName() const { return m_outputName; }
    int32_t width() const { return m_width; }
    int32_t height() const { return m_height; }
    int32_t scale() const { return m_scale; }
    int32_t refreshRate() const { return m_refreshRate; }

    LayerSurface* layerSurface() const { return m_layerSurface.get(); }
    void createLayerSurface();
    void destroyLayerSurface();

    void setShaderProgram(std::unique_ptr<ShaderProgram> program);
    std::unique_ptr<ShaderProgram> takeShaderProgram();
    ShaderProgram* shaderProgram() const { return m_shaderProgram.get(); }

    bool isDisconnected() const { return m_disconnected; }
    void setDisconnected();

    bool needsFrame() const { return m_needsFrame; }
    void setNeedsFrame(bool v) { m_needsFrame = v; }
    void render();

    void setSize(int32_t w, int32_t h) { m_width = w; m_height = h; }

    // Wayland listener callbacks (must be public for C struct init)
    static void outputGeometry(void* data, wl_output* output,
        int32_t x, int32_t y, int32_t physW, int32_t physH,
        int32_t subpixel, const char* make, const char* model, int32_t transform);
    static void outputMode(void* data, wl_output* output,
        uint32_t flags, int32_t width, int32_t height, int32_t refresh);
    static void outputDone(void* data, wl_output* output);
    static void outputScale(void* data, wl_output* output, int32_t factor);
    static void outputName(void* data, wl_output* output, const char* name);
    static void outputDescription(void* data, wl_output* output, const char* desc);

private:
    Compositor* m_compositor;
    uint32_t m_name;
    wl_output* m_output;
    std::string m_outputName;

    int32_t m_width = 0;
    int32_t m_height = 0;
    int32_t m_scale = 1;
    int32_t m_refreshRate = 60000;

    std::unique_ptr<LayerSurface> m_layerSurface;
    std::unique_ptr<ShaderProgram> m_shaderProgram;
    bool m_needsFrame = true;
    bool m_disconnected = false;
};
