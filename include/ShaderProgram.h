#pragma once
#include <GLES3/gl3.h>
#include <string>
#include "Math.h"

namespace TheWarden {

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();

    bool load(const char* vertSrc, const char* fragSrc);
    void use() const;
    void destroy();

    void setInt  (const char* name, int v)           const;
    void setFloat(const char* name, float v)         const;
    void setVec2 (const char* name, const vec2& v)   const;
    void setVec3 (const char* name, const vec3& v)   const;
    void setVec4 (const char* name, const vec4& v)   const;
    void setMat4 (const char* name, const mat4& m)   const;

    GLuint id() const { return m_prog; }
    bool   ok() const { return m_prog != 0; }

private:
    GLuint m_prog = 0;
    static GLuint compile(GLenum type, const char* src);
};

} // namespace TheWarden
