#pragma once
#include <GLES3/gl3.h>
#include <array>
#include <cstddef>
#include <memory>
#include "Math.h"
#include "ShaderProgram.h"
#include "Mesh.h"
#include "Camera.h"
#include "ResourceCache.h"

namespace TheWarden {

struct RenderConfig {
    int width  = 1080;
    int height = 1920;
    float fogDensity   = 0.035f;
    vec3  fogColor     = {0.02f, 0.02f, 0.04f};
    float ambientLight = 0.68f;
};

struct RenderLight {
    vec3 position;
    vec3 color;
    float range = 1.0f;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    bool init(const RenderConfig& cfg);
    void shutdown();
    void abandon();

    void beginFrame(float dt);
    void endFrame();

    void setCamera(Camera* cam) { m_camera = cam; }

    // Geometry
    void drawBox   (const vec3& pos, const vec3& scale, const vec4& color);
    void drawSphere(const vec3& pos, float radius,      const vec4& color);
    void drawPlane (const vec3& pos, const vec2& size,  const vec4& color);
    void drawMesh  (const Mesh& mesh, const mat4& transform, const vec4& color);
    bool drawModel(const std::string& assetName, const mat4& transform, const vec4& color);
    void setMaterial(const std::string& texturePath, float uvScale = 1.0f);
    void clearMaterial();
    void clearLights() { m_lightCount = 0; }
    void addLight(const vec3& position, const vec3& color, float range);

    // Screen-space effects
    void setBlur   (float amount);   // 0-1
    void setVignette(float strength);

    void drawText  (const std::string& text, float x, float y, float size, const vec4& color);
    void drawRect  (float x, float y, float w, float h, const vec4& color);
    void drawImage(const Texture* texture, float x, float y, float w, float h,
                   const vec4& tint = {1,1,1,1});
    void drawImageOr(const Texture* texture, float x, float y, float w, float h,
                     const vec4& tint, const vec4& fallback);
    void drawIcon(int cell, float x, float y, float size, const vec4& tint = {1,1,1,1});
    void drawCircle(float cx, float cy, float r, const vec4& color);

    const RenderConfig& config() const { return m_cfg; }

    // Screen flash / fade
    void flashScreen(const vec4& color, float duration);
    void updateEffects(float dt);
    float getFlashAlpha() const { return m_flashAlpha; }

private:
    RenderConfig   m_cfg;
    Camera*        m_camera = nullptr;
    const Texture* m_material = nullptr;
    float          m_materialUVScale = 1.0f;
    std::array<RenderLight, 4> m_lights{};
    std::size_t    m_lightCount = 0;

    ShaderProgram  m_worldShader;
    ShaderProgram  m_uiShader;
    ShaderProgram  m_postShader;

    Mesh           m_boxMesh;
    Mesh           m_sphereMesh;
    Mesh           m_planeMesh;
    Mesh           m_quadMesh;
    Mesh           m_textMesh;

    // Post-process FBO
    GLuint m_fbo = 0;
    GLuint m_fboTex = 0;
    GLuint m_rbo = 0;
    bool   m_fboOk = false;

    float m_blurAmount   = 0.0f;
    float m_vignetteStr  = 0.4f;
    float m_flashAlpha   = 0.0f;
    float m_flashTimer   = 0.0f;
    float m_flashDuration= 0.0f;
    vec4  m_flashColor   = {0,0,0,1};

    bool initShaders();
    bool initFBO();
    void renderPostProcess();
    void drawImageUV(const Texture* texture, float x, float y, float w, float h,
                     float u0, float v0, float u1, float v1, const vec4& tint);
};

// Global renderer instance (defined in Engine.cpp)
extern Renderer g_renderer;

} // namespace TheWarden
