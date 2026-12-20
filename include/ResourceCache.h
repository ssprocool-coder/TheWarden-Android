#pragma once
#include <GLES3/gl3.h>
#include <memory>
#include <string>
#include <unordered_map>
#include "Mesh.h"

namespace TheWarden {

// A GPU texture loaded from a .wtex asset (ETC2-compressed, see tools/asset_gen).
struct Texture {
    GLuint id = 0;
    int    w = 0, h = 0, mips = 0;
    bool ok() const { return id != 0; }
};

// Loads and caches textures (assets/textures/*.wtex, assets/ui/*.wtex) and models
// (assets/models/*.wmesh).  All lookups are safe: a missing/corrupt asset yields
// nullptr (logged once) and callers fall back to flat colours / procedural boxes.
// GL objects must only be touched from the render thread with a current context.
class ResourceCache {
public:
    static ResourceCache& get();

    // name is the asset path without extension, e.g. "textures/plaster", "ui/button".
    const Texture* texture(const std::string& name);
    // name is the model file stem, e.g. "desk_set" -> assets/models/desk_set.wmesh.
    const Mesh*    mesh(const std::string& name);

    void release();   // delete GL objects (context current)
    void abandon();   // context lost: forget everything, assets reload lazily
    size_t gpuTextureBytes() const { return m_texBytes; }

private:
    ResourceCache() = default;
    std::unordered_map<std::string, std::unique_ptr<Texture>> m_tex;   // null = failed (do not retry)
    std::unordered_map<std::string, std::unique_ptr<Mesh>>    m_mesh;
    size_t m_texBytes = 0;
    bool   m_etc2Failed = false;
    bool load(const std::string& name, Texture& t);
};

} // namespace TheWarden
