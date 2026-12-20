#pragma once
#include <GLES3/gl3.h>
#include <memory>
#include <string>
#include "Math.h"
#include "ShaderProgram.h"
#include "Mesh.h"
#include "Camera.h"
#include "ResourceCache.h"

namespace TheWarden {

struct RenderConfig {
    int width  = 1080;
    int height = 1920;
    float fogDensity   = 0.08f;
    vec3  fogColor     = {0.02f, 0.02f, 0.04f};
    float ambientLight = 0.08f;
    // Output gamma for lit surfaces.  Albedo/light values are authored as linear
    // numbers and the framebuffer is not sRGB, so without this the world ends up
    // around 1-5/255 (i.e. black).  Set to 1.0 to disable.
    float gamma        = 2.2f;
    // Faint light that follows the camera so that rooms without an authored
    // light are not pitch black.  Set playerGlow to 0 to disable.
    float playerGlow      = 1.0f;
    float playerGlowRange = 10.0f;
};

// Point light handed to the world shader (see Renderer::setLights).
struct PointLight {
    vec3  pos;
    vec3  color;
    float range = 8.0f;
};

class Renderer {
public:
    Renderer() = default;
    ~Renderer();

    bool init(const RenderConfig& cfg);
    void shutdown();                 // needs a current GL context
    void abandon();                  // context lost: forget GL names without GL calls
    bool isReady() const { return m_ready; }
    // Non-empty if init succeeded only partially (e.g. fallback shader in use) or failed.
    const std::string& lastError() const { return m_lastError; }

    // Surface size changed (rotation, multi-window, new surface).
    void resize(int width, int height);

    // Lights used for the world geometry drawn after this call (max 3 are used;
    // the camera "player glow" takes the 4th slot).  Pass n = 0 to clear.
    void setLights(const PointLight* lights, int n);

    void beginFrame(float dt);
    void endFrame();

    vec3 getCameraPos() const { return m_camera ? m_camera->getPosition() : vec3{0,0,0}; }
    void setCamera(Camera* cam) {
        m_camera = cam;
        if (cam) m_vp = cam->getProjection((float)m_cfg.width / (float)m_cfg.height) * cam->getView();
    }

    // ── 2D UI coordinate system ──────────────────────────────────────────────
    // All 2D draw calls take "UI units".  By default 1 unit = min(W,H)/720 pixels, so a
    // landscape screen is 720 units tall and (W/H*720) units wide whatever the phone's
    // resolution.  setUIFit() instead maps a rectangle of an authored canvas (the puzzle
    // screens use 1080x1920 space) centred and letterboxed into the screen.
    void  resetUICanvas() { m_uiS = std::max(1.0f, (float)std::min(m_cfg.width, m_cfg.height) / 720.0f); m_uiOX = m_uiOY = 0.0f; }
    void  setUIFit(float x0, float y0, float vw, float vh) {
        float W = (float)m_cfg.width, H = (float)m_cfg.height;
        m_uiS = std::min(W / vw, H / vh);
        m_uiOX = (W - vw * m_uiS) * 0.5f - x0 * m_uiS;
        m_uiOY = (H - vh * m_uiS) * 0.5f - y0 * m_uiS;
    }
    float uiWidth()  const { return (float)m_cfg.width  / m_uiS; }   // visible width in UI units
    float uiHeight() const { return (float)m_cfg.height / m_uiS; }
    vec2  screenToUI(float px, float py) const { return { (px - m_uiOX) / m_uiS, (py - m_uiOY) / m_uiS }; }
    // Geometry
    void drawBox   (const vec3& pos, const vec3& scale, const vec4& color);
    void drawSphere(const vec3& pos, float radius,      const vec4& color);
    void drawPlane (const vec3& pos, const vec2& size,  const vec4& color);
    void drawMesh  (const Mesh& mesh, const mat4& transform, const vec4& color);

    // ── Textured materials ───────────────────────────────────────────────────
    // Applies to every drawBox/drawPlane/drawMesh call until clearMaterial().
    //   WORLD: UVs are projected from world position (metres * uvScale) along the
    //          dominant normal axis, so the procedural boxes/planes tile without UVs;
    //          the draw colour only tints the texture.
    //   MESH : uses the mesh's own UVs; the draw colour multiplies the texture.
    // A null texture (asset missing) silently falls back to the flat draw colour.
    enum class MapMode { NONE = 0, WORLD = 1, MESH = 2 };
    void setMaterial(const Texture* tex, MapMode mode, float uvScale = 0.5f, float gain = 1.0f);
    void clearMaterial() { m_matTex = nullptr; m_matMode = MapMode::NONE; m_emissive = 0.0f; }
    void setEmissive(float e) { m_emissive = e; }          // self-lit amount (lamps)
    void setFlashlight(bool on) { m_flashlight = on; }      // camera-mounted spot light
    // Draw a mesh with an explicit model matrix on top of everything already drawn (first-person view model).
    void drawViewModel(const Mesh& mesh, const mat4& transform, const vec4& color);

    // Textured 2D quad (sub-rectangle u0,v0..u1,v1 of the texture). Falls back to a flat
    // `fallback` rect when tex is null.
    void drawImage(const Texture* tex, float x, float y, float w, float h, const vec4& tint,
                   float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);
    void drawImageOr(const Texture* tex, float x, float y, float w, float h, const vec4& tint, const vec4& fallback,
                     float u0 = 0, float v0 = 0, float u1 = 1, float v1 = 1);

    // Icon from the 8x4 atlas assets/ui/icons (cell = row*8+col; 0-14 inventory items by ItemID,
    // 16-23 objective/status, 24-31 touch controls).
    void drawIcon(int cell, float x, float y, float size, const vec4& tint = {1,1,1,1});

    // Screen-space effects
    void setBlur   (float amount);   // 0-1
    void setVignette(float strength);

    void drawText  (const std::string& text, float x, float y, float size, const vec4& color);
    void drawRect  (float x, float y, float w, float h, const vec4& color);
    // Text helpers (UI units). textWidth() is exact for the built-in font.
    float textWidth(const std::string& text, float size) const;
    // Word-wraps into maxW and draws; returns the number of lines drawn.
    int   drawTextWrapped(const std::string& text, float x, float y, float maxW, float size,
                          const vec4& color, float lineGap = 1.35f);
    // Soft ground shadow (flattened dark disc), used under characters and props.
    void  drawBlobShadow(const vec3& groundPos, float radius, float alpha);
    // Cheap view-frustum sphere test against the current camera.
    bool  sphereVisible(const vec3& c, float radius) const;
    void drawCircle(float cx, float cy, float r, const vec4& color);

    const RenderConfig& config() const { return m_cfg; }

    // Screen flash / fade
    void flashScreen(const vec4& color, float duration);
    void updateEffects(float dt);
    float getFlashAlpha() const { return m_flashAlpha; }

private:
    RenderConfig   m_cfg;
    Camera*        m_camera = nullptr;
    mat4           m_vp;
    float          m_uiS = 1.0f, m_uiOX = 0.0f, m_uiOY = 0.0f;

    const Texture* m_matTex   = nullptr;
    MapMode        m_matMode  = MapMode::NONE;
    float          m_uvScale  = 0.5f;
    float          m_texGain  = 1.0f;
    float          m_emissive = 0.0f;
    bool           m_flashlight = false;

    ShaderProgram  m_worldShader;
    ShaderProgram  m_uiShader;
    ShaderProgram  m_postShader;

    Mesh           m_boxMesh;
    Mesh           m_sphereMesh;
    Mesh           m_planeMesh;
    Mesh           m_quadMesh;

    // Post-process FBO
    GLuint m_fbo = 0;
    GLuint m_fboTex = 0;
    GLuint m_rbo = 0;
    bool   m_fboOk = false;

    static constexpr int MAX_ROOM_LIGHTS = 3;
    PointLight m_lights[MAX_ROOM_LIGHTS];
    int        m_lightCount = 0;
    bool       m_ready      = false;
    bool       m_simpleWorld = false;   // fallback world shader in use
    std::string m_lastError;

    float m_blurAmount   = 0.0f;
    float m_vignetteStr  = 0.4f;
    float m_flashAlpha   = 0.0f;
    float m_flashTimer   = 0.0f;
    float m_flashDuration= 0.0f;
    vec4  m_flashColor   = {0,0,0,1};

    bool initShaders();
    bool initFBO();
    void renderPostProcess();
};

// Global renderer instance (defined in Engine.cpp)
extern Renderer g_renderer;

} // namespace TheWarden
