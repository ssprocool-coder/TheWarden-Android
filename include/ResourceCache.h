#pragma once

#include "Mesh.h"
#include <memory>
#include <string>
#include <unordered_map>

namespace TheWarden {

struct Texture {
    GLuint id = 0;
    int width = 0;
    int height = 0;
    int mipLevels = 0;
};

class ResourceCache {
public:
    static ResourceCache& get();

    const Texture* texture(const std::string& assetPath);
    const Mesh* mesh(const std::string& assetName);
    void release();
    void abandon();

private:
    ResourceCache() = default;
    bool loadTexture(const std::string& assetPath, Texture& texture);

    std::unordered_map<std::string, std::unique_ptr<Texture>> m_textures;
    std::unordered_map<std::string, std::unique_ptr<Mesh>> m_meshes;
};

} // namespace TheWarden
