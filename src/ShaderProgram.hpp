#pragma once

#include "Shader.hpp"
#include <string>
#include <chrono>

class Renderer;

enum class ShaderMode {
    Shadertoy,
    Raw,
};

class ShaderProgram {
public:
    ShaderProgram(Renderer* renderer);
    ~ShaderProgram();

    bool loadShadertoy(const std::string& fragmentPath);
    bool loadRaw(const std::string& vertexPath, const std::string& fragmentPath);

    void render(int width, int height);
    void resetTime();

    ShaderMode mode() const { return m_mode; }

private:
    std::string readFile(const std::string& path);
    std::string expandPath(const std::string& path);

    Renderer* m_renderer;
    Shader m_shader;
    ShaderMode m_mode = ShaderMode::Shadertoy;

    std::chrono::steady_clock::time_point m_startTime;
    std::chrono::steady_clock::time_point m_lastFrameTime;
    int m_frameCount = 0;
};
