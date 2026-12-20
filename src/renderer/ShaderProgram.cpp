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
        GLint len; glGetShaderiv(s, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(len);
        glGetShaderInfoLog(s, len, nullptr, log.data());
        LOGE("Shader compile error: %s", log.data());
        glDeleteShader(s);
        return 0;
    }
    return s;
}

bool ShaderProgram::load(const char* vertSrc, const char* fragSrc) {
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
        GLint len; glGetProgramiv(m_prog, GL_INFO_LOG_LENGTH, &len);
        std::vector<char> log(len);
        glGetProgramInfoLog(m_prog, len, nullptr, log.data());
        LOGE("Shader link error: %s", log.data());
        glDeleteProgram(m_prog); m_prog = 0; return false;
    }
    return true;
}

void ShaderProgram::use() const { glUseProgram(m_prog); }
void ShaderProgram::destroy() { if (m_prog) { glDeleteProgram(m_prog); m_prog = 0; } }

void ShaderProgram::setInt  (const char* n, int v)           const { glUniform1i (glGetUniformLocation(m_prog,n), v); }
void ShaderProgram::setFloat(const char* n, float v)         const { glUniform1f (glGetUniformLocation(m_prog,n), v); }
void ShaderProgram::setVec2 (const char* n, const vec2& v)   const { glUniform2f (glGetUniformLocation(m_prog,n), v.x, v.y); }
void ShaderProgram::setVec3 (const char* n, const vec3& v)   const { glUniform3f (glGetUniformLocation(m_prog,n), v.x, v.y, v.z); }
void ShaderProgram::setVec3Array(const char* n, const float* values, std::size_t count) const {
    glUniform3fv(glGetUniformLocation(m_prog, n), static_cast<GLsizei>(count), values);
}
void ShaderProgram::setFloatArray(const char* n, const float* values, std::size_t count) const {
    glUniform1fv(glGetUniformLocation(m_prog, n), static_cast<GLsizei>(count), values);
}
void ShaderProgram::setVec4 (const char* n, const vec4& v)   const { glUniform4f (glGetUniformLocation(m_prog,n), v.x, v.y, v.z, v.w); }
void ShaderProgram::setMat4 (const char* n, const mat4& m)   const { glUniformMatrix4fv(glGetUniformLocation(m_prog,n), 1, GL_FALSE, m.data()); }

} // namespace TheWarden
