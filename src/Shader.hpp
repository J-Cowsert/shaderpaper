#pragma once

#include <GLES3/gl3.h>
#include <string>

class Shader {
public:
    Shader();
    ~Shader();

    bool compileFromSource(const std::string& vertexSrc, const std::string& fragmentSrc);
    void use();

    GLuint program() const { return m_program; }

    GLint getUniformLocation(const char* name);

    void setFloat(const char* name, float value);
    void setInt(const char* name, int value);
    void setVec2(const char* name, float x, float y);
    void setVec3(const char* name, float x, float y, float z);
    void setVec4(const char* name, float x, float y, float z, float w);

private:
    GLuint compileShader(GLenum type, const std::string& source);

    GLuint m_program = 0;
};
