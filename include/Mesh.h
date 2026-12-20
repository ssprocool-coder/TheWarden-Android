#pragma once
#include <GLES3/gl3.h>
#include <cstdint>
#include <vector>
#include "Math.h"

namespace TheWarden {

struct Vertex {
    vec3 position;
    vec3 normal;
    vec2 texCoord;
};

class Mesh {
public:
    Mesh() = default;
    ~Mesh();
    Mesh(const Mesh&) = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& other) noexcept;
    Mesh& operator=(Mesh&& other) noexcept;

    void upload(const std::vector<Vertex>& verts,
                const std::vector<uint32_t>& indices,
                GLenum usage = GL_STATIC_DRAW);
    void draw()  const;
    void destroy();
    void abandon();
    static bool loadWMesh(const std::vector<uint8_t>& bytes, Mesh& out);

    // Procedural shapes
    static Mesh createBox   (float w, float h, float d);
    static Mesh createPlane (float w, float d, int divisions = 1);
    static Mesh createSphere(float r, int slices = 16, int stacks = 8);
    static Mesh createCylinder(float r, float h, int slices = 12);

    bool ok() const { return m_vao != 0; }

private:
    GLuint m_vao = 0;
    GLuint m_vbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_count = 0;
};

} // namespace TheWarden
