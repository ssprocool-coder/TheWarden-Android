#include "Mesh.h"
#include "Logger.h"
#include <cmath>

namespace TheWarden {

Mesh::~Mesh() { destroy(); }

void Mesh::upload(const std::vector<Vertex>& verts,
                  const std::vector<uint32_t>& indices) {
    destroy();
    glGenVertexArrays(1, &m_vao);
    glGenBuffers(1, &m_vbo);
    glGenBuffers(1, &m_ebo);

    glBindVertexArray(m_vao);

    glBindBuffer(GL_ARRAY_BUFFER, m_vbo);
    glBufferData(GL_ARRAY_BUFFER,
                 (GLsizeiptr)(verts.size() * sizeof(Vertex)),
                 verts.data(), GL_STATIC_DRAW);

    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, m_ebo);
    glBufferData(GL_ELEMENT_ARRAY_BUFFER,
                 (GLsizeiptr)(indices.size() * sizeof(uint32_t)),
                 indices.data(), GL_STATIC_DRAW);

    // position
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, position));
    // normal
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, normal));
    // texcoord
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex),
                          (void*)offsetof(Vertex, texCoord));

    glBindVertexArray(0);
    m_count = (GLsizei)indices.size();
}

void Mesh::draw() const {
    if (!m_vao) return;
    glBindVertexArray(m_vao);
    glDrawElements(GL_TRIANGLES, m_count, GL_UNSIGNED_INT, nullptr);
    glBindVertexArray(0);
}

void Mesh::destroy() {
    if (m_vao) { glDeleteVertexArrays(1, &m_vao); m_vao = 0; }
    if (m_vbo) { glDeleteBuffers(1, &m_vbo); m_vbo = 0; }
    if (m_ebo) { glDeleteBuffers(1, &m_ebo); m_ebo = 0; }
    m_count = 0;
}

// ── Box ───────────────────────────────────────────────────────────────────────
Mesh Mesh::createBox(float w, float h, float d) {
    float hw = w*.5f, hh = h*.5f, hd = d*.5f;
    // 6 faces × 4 verts
    std::vector<Vertex> v = {
        // Front  +z
        {{-hw,-hh, hd},{0,0,1},{0,0}},{{hw,-hh, hd},{0,0,1},{1,0}},
        {{ hw, hh, hd},{0,0,1},{1,1}},{{-hw, hh, hd},{0,0,1},{0,1}},
        // Back   -z
        {{ hw,-hh,-hd},{0,0,-1},{0,0}},{{-hw,-hh,-hd},{0,0,-1},{1,0}},
        {{-hw, hh,-hd},{0,0,-1},{1,1}},{{ hw, hh,-hd},{0,0,-1},{0,1}},
        // Left   -x
        {{-hw,-hh,-hd},{-1,0,0},{0,0}},{{-hw,-hh, hd},{-1,0,0},{1,0}},
        {{-hw, hh, hd},{-1,0,0},{1,1}},{{-hw, hh,-hd},{-1,0,0},{0,1}},
        // Right  +x
        {{ hw,-hh, hd},{1,0,0},{0,0}},{{ hw,-hh,-hd},{1,0,0},{1,0}},
        {{ hw, hh,-hd},{1,0,0},{1,1}},{{ hw, hh, hd},{1,0,0},{0,1}},
        // Top    +y
        {{-hw, hh, hd},{0,1,0},{0,0}},{{ hw, hh, hd},{0,1,0},{1,0}},
        {{ hw, hh,-hd},{0,1,0},{1,1}},{{-hw, hh,-hd},{0,1,0},{0,1}},
        // Bottom -y
        {{-hw,-hh,-hd},{0,-1,0},{0,0}},{{ hw,-hh,-hd},{0,-1,0},{1,0}},
        {{ hw,-hh, hd},{0,-1,0},{1,1}},{{-hw,-hh, hd},{0,-1,0},{0,1}},
    };
    std::vector<uint32_t> idx;
    for (uint32_t f = 0; f < 6; ++f) {
        uint32_t b = f*4;
        idx.insert(idx.end(), {b,b+1,b+2, b,b+2,b+3});
    }
    Mesh m; m.upload(v, idx); return m;
}

// ── Plane ─────────────────────────────────────────────────────────────────────
Mesh Mesh::createPlane(float w, float d, int div) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    float hw = w*.5f, hd = d*.5f;
    for (int zi = 0; zi <= div; ++zi)
        for (int xi = 0; xi <= div; ++xi) {
            float fx = -hw + w * xi / div;
            float fz = -hd + d * zi / div;
            verts.push_back({{fx,0,fz},{0,1,0},{(float)xi/div,(float)zi/div}});
        }
    for (int zi = 0; zi < div; ++zi)
        for (int xi = 0; xi < div; ++xi) {
            uint32_t b = (uint32_t)(zi*(div+1)+xi);
            idx.insert(idx.end(), {b,b+1,b+(uint32_t)(div+1)+1,
                                   b,b+(uint32_t)(div+1)+1,b+(uint32_t)(div+1)});
        }
    Mesh m; m.upload(verts, idx); return m;
}

// ── Sphere ────────────────────────────────────────────────────────────────────
Mesh Mesh::createSphere(float r, int slices, int stacks) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    for (int i = 0; i <= stacks; ++i) {
        float phi = PI * i / stacks - PI*.5f;
        float y   = r * std::sin(phi);
        float cr  = r * std::cos(phi);
        for (int j = 0; j <= slices; ++j) {
            float theta = 2*PI * j / slices;
            float x = cr * std::cos(theta);
            float z = cr * std::sin(theta);
            vec3 n = {x/r, y/r, z/r};
            verts.push_back({{x,y,z}, n, {(float)j/slices,(float)i/stacks}});
        }
    }
    for (int i = 0; i < stacks; ++i)
        for (int j = 0; j < slices; ++j) {
            uint32_t a=(uint32_t)(i*(slices+1)+j),
                     b=a+1,
                     c=(uint32_t)((i+1)*(slices+1)+j),
                     d=c+1;
            idx.insert(idx.end(), {a,c,b, b,c,d});
        }
    Mesh m; m.upload(verts, idx); return m;
}

// ── Cylinder ──────────────────────────────────────────────────────────────────
Mesh Mesh::createCylinder(float r, float h, int slices) {
    std::vector<Vertex> verts;
    std::vector<uint32_t> idx;
    float hh = h*.5f;
    for (int i = 0; i <= slices; ++i) {
        float theta = 2*PI * i / slices;
        float x = r * std::cos(theta), z = r * std::sin(theta);
        vec3 n = {x/r, 0, z/r};
        verts.push_back({{x,-hh,z},n,{(float)i/slices, 0}});
        verts.push_back({{x, hh,z},n,{(float)i/slices, 1}});
    }
    for (int i = 0; i < slices; ++i) {
        uint32_t b=(uint32_t)(i*2);
        idx.insert(idx.end(), {b,b+2,b+1, b+1,b+2,b+3});
    }
    Mesh m; m.upload(verts, idx); return m;
}

} // namespace TheWarden
