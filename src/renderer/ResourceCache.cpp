#include "ResourceCache.h"
#include "AssetManager.h"
#include "Logger.h"
#include <cstring>

#ifndef GL_COMPRESSED_RGB8_ETC2
#define GL_COMPRESSED_RGB8_ETC2 0x9274
#endif
#ifndef GL_COMPRESSED_RGBA8_ETC2_EAC
#define GL_COMPRESSED_RGBA8_ETC2_EAC 0x9278
#endif

namespace TheWarden {

ResourceCache& ResourceCache::get() { static ResourceCache c; return c; }

// .wtex: 'WTX1' u16 w u16 h u8 fmt(0=ETC2_RGB8,1=ETC2_RGBA8_EAC) u8 mips | mips * (u32 size, blocks)
bool ResourceCache::load(const std::string& name, Texture& t) {
    std::vector<uint8_t> b;
    if (!AssetManager::get().readBinary(name + ".wtex", b)) return false;
    if (b.size() < 10 || std::memcmp(b.data(), "WTX1", 4) != 0) { LOGW("Bad texture header: %s", name.c_str()); return false; }
    uint16_t w, h; std::memcpy(&w, &b[4], 2); std::memcpy(&h, &b[6], 2);
    int fmt = b[8], mips = b[9];
    if (w == 0 || h == 0 || mips < 1 || mips > 12 || fmt > 1) { LOGW("Bad texture params: %s", name.c_str()); return false; }
    GLenum glfmt = fmt ? GL_COMPRESSED_RGBA8_ETC2_EAC : GL_COMPRESSED_RGB8_ETC2;

    glGetError();                                   // clear
    GLuint id = 0; glGenTextures(1, &id);
    if (!id) return false;
    glBindTexture(GL_TEXTURE_2D, id);
    size_t off = 10, bytes = 0;
    int lw = w, lh = h;
    for (int l = 0; l < mips; ++l) {
        if (off + 4 > b.size()) { glDeleteTextures(1, &id); LOGW("Truncated texture: %s", name.c_str()); return false; }
        uint32_t sz; std::memcpy(&sz, &b[off], 4); off += 4;
        if (off + sz > b.size()) { glDeleteTextures(1, &id); LOGW("Truncated texture: %s", name.c_str()); return false; }
        glCompressedTexImage2D(GL_TEXTURE_2D, l, glfmt, lw, lh, 0, (GLsizei)sz, &b[off]);
        off += sz; bytes += sz;
        lw = lw > 1 ? lw / 2 : 1; lh = lh > 1 ? lh / 2 : 1;
    }
    if (glGetError() != GL_NO_ERROR) {              // e.g. a GPU/driver without ETC2 (not expected on GLES 3.0)
        glDeleteTextures(1, &id);
        if (!m_etc2Failed) { m_etc2Failed = true; LOGE("glCompressedTexImage2D (ETC2) failed for %s -- running untextured", name.c_str()); }
        return false;
    }
    const bool ui = name.compare(0, 3, "ui/") == 0;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mips > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, mips - 1);
    GLint wrap = ui ? GL_CLAMP_TO_EDGE : GL_REPEAT;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrap);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrap);
    t.id = id; t.w = w; t.h = h; t.mips = mips;
    m_texBytes += bytes;
    LOGD("Texture loaded: %s %dx%d mips=%d fmt=%d (%zu bytes)", name.c_str(), w, h, mips, fmt, bytes);
    return true;
}

const Texture* ResourceCache::texture(const std::string& name) {
    auto it = m_tex.find(name);
    if (it != m_tex.end()) return it->second.get();
    std::unique_ptr<Texture> t(new Texture());
    if (!load(name, *t)) { LOGW("Texture unavailable (using fallback colour): %s", name.c_str()); t.reset(); }
    const Texture* r = t.get();
    m_tex[name] = std::move(t);
    return r;
}

const Mesh* ResourceCache::mesh(const std::string& name) {
    auto it = m_mesh.find(name);
    if (it != m_mesh.end()) return it->second.get();
    std::unique_ptr<Mesh> m(new Mesh());
    std::vector<uint8_t> b;
    if (!AssetManager::get().readBinary("models/" + name + ".wmesh", b) || !Mesh::loadWMesh(b, *m)) {
        LOGW("Model unavailable (using procedural fallback): %s", name.c_str());
        m.reset();
    }
    const Mesh* r = m.get();
    m_mesh[name] = std::move(m);
    return r;
}

void ResourceCache::release() {
    for (auto& kv : m_tex) if (kv.second && kv.second->id) glDeleteTextures(1, &kv.second->id);
    for (auto& kv : m_mesh) if (kv.second) kv.second->destroy();
    m_tex.clear(); m_mesh.clear(); m_texBytes = 0;
}

void ResourceCache::abandon() {
    for (auto& kv : m_mesh) if (kv.second) kv.second->abandon();
    m_tex.clear(); m_mesh.clear(); m_texBytes = 0; m_etc2Failed = false;
}

} // namespace TheWarden
