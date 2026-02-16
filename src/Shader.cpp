#include "Shader.hpp"
#include <cstdio>

Shader::Shader() = default;

Shader::~Shader() {
    if (m_program) glDeleteProgram(m_program);
}

GLuint Shader::compileShader(GLenum type, const std::string& source) {
    GLuint shader = glCreateShader(type);
    const char* src = source.c_str();
    glShaderSource(shader, 1, &src, nullptr);
    glCompileShader(shader);

    GLint success;
    glGetShaderiv(shader, GL_COMPILE_STATUS, &success);
    if (!success) {
        char log[1024];
        glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
        const char* typeName = (type == GL_VERTEX_SHADER) ? "vertex" : "fragment";
        fprintf(stderr, "Shader compilation error (%s):\n%s\n", typeName, log);
        glDeleteShader(shader);
        return 0;
    }

    return shader;
}

bool Shader::compileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc) {
    if (m_program) {
        glDeleteProgram(m_program);
        m_program = 0;
    }

    GLuint vert = compileShader(GL_VERTEX_SHADER, vertexSrc);
    if (!vert) return false;

    GLuint frag = compileShader(GL_FRAGMENT_SHADER, fragmentSrc);
    if (!frag) {
        glDeleteShader(vert);
        return false;
    }

    m_program = glCreateProgram();
    glAttachShader(m_program, vert);
    glAttachShader(m_program, frag);
    glLinkProgram(m_program);

    glDeleteShader(vert);
    glDeleteShader(frag);

    GLint success;
    glGetProgramiv(m_program, GL_LINK_STATUS, &success);
    if (!success) {
        char log[1024];
        glGetProgramInfoLog(m_program, sizeof(log), nullptr, log);
        fprintf(stderr, "Shader link error:\n%s\n", log);
        glDeleteProgram(m_program);
        m_program = 0;
        return false;
    }

    return true;
}

void Shader::use() {
    glUseProgram(m_program);
}

GLint Shader::getUniformLocation(const char* name) {
    return glGetUniformLocation(m_program, name);
}

void Shader::setFloat(const char* name, float value) {
    glUniform1f(getUniformLocation(name), value);
}

void Shader::setInt(const char* name, int value) {
    glUniform1i(getUniformLocation(name), value);
}

void Shader::setVec2(const char* name, float x, float y) {
    glUniform2f(getUniformLocation(name), x, y);
}

void Shader::setVec3(const char* name, float x, float y, float z) {
    glUniform3f(getUniformLocation(name), x, y, z);
}

void Shader::setVec4(const char* name, float x, float y, float z, float w) {
    glUniform4f(getUniformLocation(name), x, y, z, w);
}
