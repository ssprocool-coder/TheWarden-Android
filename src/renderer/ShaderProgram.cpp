#include "ShaderProgram.h"
#include "Logger.h"
#include <vector>

namespace TheWarden {

ShaderProgram::~ShaderProgram() { destroy(); }

GLuint ShaderProgram::compile(GLenum type, const char* src) {
    GLuint s = glCreateShader(type);
    glShaderSource(s, 1, &src, nullptr);
    glCompileShader(s);
    GLint ok;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)(len > 1 ? len : 1), 0);
        glGetShaderInfoLog(s, (GLsizei)log.size(), nullptr, log.data());
        LOGE("%s shader compile error: %s",
             type == GL_VERTEX_SHADER ? "Vertex" : "Fragment", log.data());
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool ShaderProgram::load(const char* vertSrc, const char* fragSrc) {
    destroy();   // allow reload (e.g. after context loss) without leaking
    GLuint vert = compile(GL_VERTEX_SHADER,   vertSrc);
    GLuint frag = compile(GL_FRAGMENT_SHADER, fragSrc);
    if (!vert || !frag) { glDeleteShader(vert); glDeleteShader(frag); return false; }

    m_prog = glCreateProgram();
    glAttachShader(m_prog, vert);
    glAttachShader(m_prog, frag);
    glLinkProgram(m_prog);
    glDeleteShader(vert);
    glDeleteShader(frag);

    GLint ok;
    glGetProgramiv(m_prog, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint len = 0; glGetProgramiv(m_prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log((size_t)(len > 1 ? len : 1), 0);
        glGetProgramInfoLog(m_prog, (GLsizei)log.size(), nullptr, log.data());
        LOGE("Shader link error: %s", log.data());
        glDeleteProgram(m_prog); m_prog = 0; return false;
    }
    return true;
}

GLint ShaderProgram::loc(const char* n) const {
    for (int i = 0; i < m_nLoc; ++i) if (m_locs[i].name == n) return m_locs[i].loc;
    GLint l = glGetUniformLocation(m_prog, n);
    if (m_nLoc < 40) m_locs[m_nLoc++] = {n, l};
    return l;
}

void ShaderProgram::use() const { glUseProgram(m_prog); }
void ShaderProgram::destroy() { if (m_prog) { glDeleteProgram(m_prog); m_prog = 0; } m_nLoc = 0; }

void ShaderProgram::setInt  (const char* n, int v)           const { glUniform1i (loc(n), v); }
void ShaderProgram::setFloat(const char* n, float v)         const { glUniform1f (loc(n), v); }
void ShaderProgram::setVec2 (const char* n, const vec2& v)   const { glUniform2f (loc(n), v.x, v.y); }
void ShaderProgram::setVec3 (const char* n, const vec3& v)   const { glUniform3f (loc(n), v.x, v.y, v.z); }
void ShaderProgram::setVec4 (const char* n, const vec4& v)   const { glUniform4f (loc(n), v.x, v.y, v.z, v.w); }
void ShaderProgram::setMat4 (const char* n, const mat4& m)   const { glUniformMatrix4fv(loc(n), 1, GL_FALSE, m.data()); }
void ShaderProgram::setFloatArray(const char* n, const float* v, int c) const { glUniform1fv(loc(n), c, v); }
void ShaderProgram::setVec3Array (const char* n, const float* v, int c) const { glUniform3fv(loc(n), c, v); }

} // namespace TheWarden
