#include "ShaderProgram.hpp"
#include "Renderer.hpp"

#include <fstream>
#include <sstream>
#include <cstdio>
#include <cstdlib>
#include <wordexp.h>

static const char* shadertoyVertexShader = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;

void main() {
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

static const char* shadertoyFragmentPrefix = R"(#version 300 es
precision highp float;

uniform vec3 iResolution;
uniform float iTime;
uniform float iTimeDelta;
uniform int iFrame;
uniform vec4 iMouse;

out vec4 FragColor;

)";

static const char* shadertoyFragmentSuffix = R"(

void main() {
    mainImage(FragColor, gl_FragCoord.xy);
}
)";

static const char* defaultVertexShader = R"(#version 300 es
precision highp float;
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aTexCoord;
out vec2 vTexCoord;

void main() {
    vTexCoord = aTexCoord;
    gl_Position = vec4(aPos, 0.0, 1.0);
}
)";

ShaderProgram::ShaderProgram(Renderer* renderer)
    : m_renderer(renderer) {
    m_startTime = std::chrono::steady_clock::now();
    m_lastFrameTime = m_startTime;
}

ShaderProgram::~ShaderProgram() = default;

std::string ShaderProgram::expandPath(const std::string& path) {
    wordexp_t result;
    if (wordexp(path.c_str(), &result, WRDE_NOCMD) == 0 && result.we_wordc > 0) {
        std::string expanded = result.we_wordv[0];
        wordfree(&result);
        return expanded;
    }
    return path;
}

std::string ShaderProgram::readFile(const std::string& path) {
    std::string expanded = expandPath(path);
    std::ifstream file(expanded);
    if (!file.is_open()) {
        fprintf(stderr, "Failed to open shader file: %s\n", expanded.c_str());
        return "";
    }
    std::stringstream ss;
    ss << file.rdbuf();
    return ss.str();
}

bool ShaderProgram::loadShadertoy(const std::string& fragmentPath) {
    m_mode = ShaderMode::Shadertoy;

    std::string userCode = readFile(fragmentPath);
    if (userCode.empty()) return false;

    std::string fullFragment = std::string(shadertoyFragmentPrefix) + userCode + shadertoyFragmentSuffix;

    if (!m_shader.compileFromSource(shadertoyVertexShader, fullFragment)) {
        fprintf(stderr, "Failed to compile Shadertoy shader: %s\n", fragmentPath.c_str());
        return false;
    }

    resetTime();
    fprintf(stderr, "Loaded Shadertoy shader: %s\n", fragmentPath.c_str());
    return true;
}

bool ShaderProgram::loadRaw(const std::string& vertexPath, const std::string& fragmentPath) {
    m_mode = ShaderMode::Raw;

    std::string vertSrc = vertexPath.empty() ? defaultVertexShader : readFile(vertexPath);
    std::string fragSrc = readFile(fragmentPath);

    if (vertSrc.empty() || fragSrc.empty()) return false;

    if (!m_shader.compileFromSource(vertSrc, fragSrc)) {
        fprintf(stderr, "Failed to compile raw shader: %s, %s\n",
                vertexPath.c_str(), fragmentPath.c_str());
        return false;
    }

    resetTime();
    fprintf(stderr, "Loaded raw shader: %s + %s\n", vertexPath.c_str(), fragmentPath.c_str());
    return true;
}

void ShaderProgram::render(int width, int height) {
    auto now = std::chrono::steady_clock::now();
    float time = std::chrono::duration<float>(now - m_startTime).count();
    float timeDelta = std::chrono::duration<float>(now - m_lastFrameTime).count();
    m_lastFrameTime = now;

    m_shader.use();

    m_shader.setVec3("iResolution", static_cast<float>(width), static_cast<float>(height), 1.0f);
    m_shader.setFloat("iTime", time);
    m_shader.setFloat("iTimeDelta", timeDelta);
    m_shader.setInt("iFrame", m_frameCount);
    m_shader.setVec4("iMouse", 0.0f, 0.0f, 0.0f, 0.0f);

    m_renderer->drawQuad();

    m_frameCount++;
}

void ShaderProgram::resetTime() {
    m_startTime = std::chrono::steady_clock::now();
    m_lastFrameTime = m_startTime;
    m_frameCount = 0;
}
