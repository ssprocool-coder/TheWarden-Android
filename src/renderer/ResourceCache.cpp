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

ResourceCache& ResourceCache::get() {
    static ResourceCache cache;
    return cache;
}

bool ResourceCache::loadTexture(const std::string& assetPath, Texture& texture) {
    std::vector<uint8_t> bytes;
    if (!AssetManager::get().readBinary(assetPath + ".wtex", bytes)) return false;
    if (bytes.size() < 10 || std::memcmp(bytes.data(), "WTX1", 4) != 0) {
        LOGW("Invalid texture header: %s", assetPath.c_str());
        return false;
    }

    uint16_t width = 0, height = 0;
    std::memcpy(&width, bytes.data() + 4, sizeof(width));
    std::memcpy(&height, bytes.data() + 6, sizeof(height));
    const uint8_t format = bytes[8];
    const uint8_t mipLevels = bytes[9];
    if (!width || !height || format > 1 || mipLevels == 0 || mipLevels > 12) {
        LOGW("Invalid texture dimensions/format: %s", assetPath.c_str());
        return false;
    }

    const GLenum glFormat = format == 0 ? GL_COMPRESSED_RGB8_ETC2 : GL_COMPRESSED_RGBA8_ETC2_EAC;
    const size_t bytesPerBlock = format == 0 ? 8u : 16u;
    size_t offset = 10;
    int mipWidth = width;
    int mipHeight = height;
    glGetError();

    GLuint id = 0;
    glGenTextures(1, &id);
    if (!id) {
        LOGW("Unable to allocate texture: %s", assetPath.c_str());
        return false;
    }
    glBindTexture(GL_TEXTURE_2D, id);

    for (uint8_t level = 0; level < mipLevels; ++level) {
        if (offset > bytes.size() || bytes.size() - offset < sizeof(uint32_t)) {
            LOGW("Truncated mip header: %s", assetPath.c_str());
            glDeleteTextures(1, &id);
            return false;
        }

        uint32_t payloadSize = 0;
        std::memcpy(&payloadSize, bytes.data() + offset, sizeof(payloadSize));
        offset += sizeof(payloadSize);
        const size_t blocksX = (static_cast<size_t>(mipWidth) + 3u) / 4u;
        const size_t blocksY = (static_cast<size_t>(mipHeight) + 3u) / 4u;
        const size_t expectedSize = blocksX * blocksY * bytesPerBlock;
        if (payloadSize != expectedSize || payloadSize > bytes.size() - offset) {
            LOGW("Invalid/truncated texture mip %u: %s", level, assetPath.c_str());
            glDeleteTextures(1, &id);
            return false;
        }

        glCompressedTexImage2D(GL_TEXTURE_2D, level, glFormat,
                               mipWidth, mipHeight, 0,
                               static_cast<GLsizei>(payloadSize), bytes.data() + offset);
        offset += payloadSize;
        mipWidth = mipWidth > 1 ? mipWidth / 2 : 1;
        mipHeight = mipHeight > 1 ? mipHeight / 2 : 1;
    }
    if (offset != bytes.size() || glGetError() != GL_NO_ERROR) {
        LOGW("Texture upload failed or has trailing data: %s", assetPath.c_str());
        glDeleteTextures(1, &id);
        return false;
    }

    const bool ui = assetPath.compare(0, 3, "ui/") == 0;
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER,
                    mipLevels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAX_LEVEL, mipLevels - 1);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, ui ? GL_CLAMP_TO_EDGE : GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, ui ? GL_CLAMP_TO_EDGE : GL_REPEAT);

    texture.id = id;
    texture.width = width;
    texture.height = height;
    texture.mipLevels = mipLevels;
    LOGI("Loaded texture %s (%ux%u, %u mip levels)", assetPath.c_str(),
         width, height, mipLevels);
    return true;
}

const Texture* ResourceCache::texture(const std::string& assetPath) {
    auto found = m_textures.find(assetPath);
    if (found != m_textures.end()) return found->second.get();

    std::unique_ptr<Texture> loaded(new Texture());
    if (!loadTexture(assetPath, *loaded)) {
        LOGW("Texture unavailable; using flat-color fallback: %s", assetPath.c_str());
        loaded.reset();
    }
    const Texture* result = loaded.get();
    m_textures.emplace(assetPath, std::move(loaded));
    return result;
}

const Mesh* ResourceCache::mesh(const std::string& assetName) {
    auto found = m_meshes.find(assetName);
    if (found != m_meshes.end()) return found->second.get();

    std::unique_ptr<Mesh> loaded(new Mesh());
    std::vector<uint8_t> bytes;
    if (!AssetManager::get().readBinary("models/" + assetName + ".wmesh", bytes) ||
        !Mesh::loadWMesh(bytes, *loaded)) {
        LOGW("Model unavailable or malformed; using procedural geometry: %s", assetName.c_str());
        loaded.reset();
    } else {
        LOGI("Loaded model %s", assetName.c_str());
    }
    const Mesh* result = loaded.get();
    m_meshes.emplace(assetName, std::move(loaded));
    return result;
}

void ResourceCache::release() {
    for (auto& entry : m_textures) {
        if (entry.second && entry.second->id) glDeleteTextures(1, &entry.second->id);
    }
    for (auto& entry : m_meshes) {
        if (entry.second) entry.second->destroy();
    }
    m_textures.clear();
    m_meshes.clear();
}

void ResourceCache::abandon() {
    for (auto& entry : m_meshes) {
        if (entry.second) entry.second->abandon();
    }
    m_textures.clear();
    m_meshes.clear();
}

} // namespace TheWarden
