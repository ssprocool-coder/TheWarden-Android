#pragma once
#include <GLES3/gl3.h>
#include <cstddef>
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

    // A Mesh owns GL objects, so it must never be copied.  (The original class
    // was implicitly copyable: `m_boxMesh = Mesh::createBox(...)` copied the GL
    // ids and then the temporary's destructor deleted them, leaving every mesh
    // in Renderer pointing at deleted buffers -> nothing was ever drawn.)
    Mesh(const Mesh&)            = delete;
    Mesh& operator=(const Mesh&) = delete;
    Mesh(Mesh&& o) noexcept;
    Mesh& operator=(Mesh&& o) noexcept;

    void upload(const std::vector<Vertex>& verts,
                const std::vector<uint32_t>& indices);
    void draw()  const;
    void destroy();
    // Forget the GL names without calling GL (used after the EGL context was lost).
    void abandon();

    // Procedural shapes
    static Mesh createBox   (float w, float h, float d);
    static Mesh createPlane (float w, float d, int divisions = 1);
    static Mesh createSphere(float r, int slices = 16, int stacks = 8);
    static Mesh createCylinder(float r, float h, int slices = 12);

    // Load the compact .wmesh format produced by tools/asset_gen/gen_models.py.
    static bool loadWMesh(const std::vector<uint8_t>& bytes, Mesh& out);

    bool ok() const { return m_vao != 0; }

private:
    GLuint m_vao = 0;
    GLuint m_vbo = 0;
    GLuint m_ebo = 0;
    GLsizei m_count = 0;
};

} // namespace TheWarden
