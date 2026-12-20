#pragma once
#include <GLES3/gl3.h>
#include <string>
#include "Math.h"

namespace TheWarden {

class ShaderProgram {
public:
    ShaderProgram() = default;
    ~ShaderProgram();
    ShaderProgram(const ShaderProgram&)            = delete;   // owns a GL program
    ShaderProgram& operator=(const ShaderProgram&) = delete;

    bool load(const char* vertSrc, const char* fragSrc);
    void use() const;
    void destroy();
    void abandon() { m_prog = 0; m_nLoc = 0; }   // context lost: forget the name, no GL call

    void setInt  (const char* name, int v)           const;
    void setFloat(const char* name, float v)         const;
    void setVec2 (const char* name, const vec2& v)   const;
    void setVec3 (const char* name, const vec3& v)   const;
    void setVec4 (const char* name, const vec4& v)   const;
    void setMat4 (const char* name, const mat4& m)   const;
    // Uniform arrays (count elements, tightly packed)
    void setFloatArray(const char* name, const float* v, int count) const;
    void setVec3Array (const char* name, const float* v, int count) const;

    GLuint id() const { return m_prog; }
    bool   ok() const { return m_prog != 0; }

private:
    GLint loc(const char* name) const;   // cached by literal pointer (all callers pass literals)
    struct LocEntry { const char* name; GLint loc; };
    mutable LocEntry m_locs[40];
    mutable int      m_nLoc = 0;
    GLuint m_prog = 0;
    static GLuint compile(GLenum type, const char* src);
};

} // namespace TheWarden
