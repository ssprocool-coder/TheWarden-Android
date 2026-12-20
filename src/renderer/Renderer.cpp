#include "Renderer.h"
#include "Logger.h"
#include <cstring>
#include <cmath>
#include <cctype>
#include <algorithm>

namespace TheWarden {

// ── GLSL sources (embedded) ───────────────────────────────────────────────────

static const char* WORLD_VERT = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
layout(location=2) in vec2 aUV;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vWorldPos;
out vec3 vNormal;
out vec2 vUV;
void main(){
    vec4 wp = uModel * vec4(aPos,1.0);
    vWorldPos = wp.xyz;
    vNormal   = mat3(uModel)*aNorm;
    vUV       = aUV;
    gl_Position = uMVP * vec4(aPos,1.0);
}
)GLSL";

static const char* WORLD_FRAG = R"GLSL(#version 300 es
precision mediump float;
in vec3 vWorldPos;
in vec3 vNormal;
in vec2 vUV;
uniform vec4  uColor;
uniform vec3  uLightPos[4];
uniform vec3  uLightColor[4];
uniform float uLightRange[4];
uniform int   uNumLights;
uniform float uAmbient;
uniform float uFogDensity;
uniform vec3  uFogColor;
uniform vec3  uCamPos;
uniform sampler2D uTex;
uniform int uUseTex;
uniform float uUVScale;
out vec4 fragColor;
void main(){
    vec3 n = normalize(vNormal);
    vec3 diff = vec3(0.0);
    for(int i=0;i<uNumLights&&i<4;i++){
        vec3 ld  = uLightPos[i] - vWorldPos;
        float d  = length(ld);
        float att= clamp(1.0-d/uLightRange[i], 0.0, 1.0);
        att *= att;
        float nd = max(dot(n, normalize(ld)), 0.0);
        diff    += uLightColor[i] * nd * att;
    }
    vec3 baseCol = uColor.rgb;
    if (uUseTex != 0) baseCol = texture(uTex, vUV * uUVScale).rgb * max(uColor.rgb, vec3(0.45));
    vec3 lit     = baseCol * (uAmbient + diff);
    // Fog
    float fd  = length(uCamPos - vWorldPos);
    float fog = 1.0 - exp(-uFogDensity * fd);
    vec3 final= mix(lit, uFogColor, clamp(fog,0.0,1.0));
    fragColor  = vec4(final, uColor.a);
}
)GLSL";

static const char* UI_VERT = R"GLSL(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=1) in vec2 aUV;
uniform vec2 uOffset;
uniform vec2 uScale;
uniform vec2 uScreen;
uniform vec4 uUV;
out vec2 vUV;
void main(){
    vec2 local = aPos * 0.5 + 0.5;
    vec2 p = (local * uScale + uOffset) / uScreen * 2.0 - 1.0;
    p.y = -p.y;
    gl_Position = vec4(p, 0.0, 1.0);
    vUV = mix(uUV.xy, uUV.zw, aUV);
}
)GLSL";

static const char* UI_FRAG = R"GLSL(#version 300 es
precision mediump float;
in vec2 vUV;
uniform vec4 uColor;
uniform sampler2D uTex;
uniform int uUseTex;
out vec4 fragColor;
void main(){ fragColor = uColor * (uUseTex != 0 ? texture(uTex, vUV) : vec4(1.0)); }
)GLSL";

// ── Renderer impl ─────────────────────────────────────────────────────────────
Renderer::~Renderer() { shutdown(); }

bool Renderer::init(const RenderConfig& cfg) {
    m_cfg = cfg;
    glViewport(0, 0, cfg.width, cfg.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (!initShaders()) return false;
    if (!initFBO())     return false;

    m_boxMesh    = Mesh::createBox(1,1,1);
    m_sphereMesh = Mesh::createSphere(0.5f, 12, 8);
    m_planeMesh  = Mesh::createPlane(1,1);

    // Simple quad for post-process / UI
    std::vector<Vertex> qv = {
        {{-1,-1,0},{0,1,0},{0,0}},
        {{ 1,-1,0},{1,1,0},{1,0}},
        {{ 1, 1,0},{1,0,0},{1,1}},
        {{-1, 1,0},{0,0,0},{0,1}},
    };
    std::vector<uint32_t> qi = {0,1,2,0,2,3};
    m_quadMesh.upload(qv, qi);

    LOGI("Renderer initialised %d x %d", cfg.width, cfg.height);
    return true;
}

bool Renderer::initShaders() {
    if (!m_worldShader.load(WORLD_VERT, WORLD_FRAG)) {
        LOGE("World shader failed"); return false;
    }
    if (!m_uiShader.load(UI_VERT, UI_FRAG)) {
        LOGE("UI shader failed"); return false;
    }
    return true;
}

bool Renderer::initFBO() {
    glGenFramebuffers(1, &m_fbo);
    glBindFramebuffer(GL_FRAMEBUFFER, m_fbo);

    glGenTextures(1, &m_fboTex);
    glBindTexture(GL_TEXTURE_2D, m_fboTex);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, m_cfg.width, m_cfg.height,
                 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, m_fboTex, 0);

    glGenRenderbuffers(1, &m_rbo);
    glBindRenderbuffer(GL_RENDERBUFFER, m_rbo);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, m_cfg.width, m_cfg.height);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, m_rbo);

    m_fboOk = (glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    if (!m_fboOk) LOGW("FBO incomplete — post-process disabled");
    return true;
}

void Renderer::shutdown() {
    ResourceCache::get().release();
    m_worldShader.destroy();
    m_uiShader.destroy();
    m_boxMesh.destroy();
    m_sphereMesh.destroy();
    m_planeMesh.destroy();
    m_quadMesh.destroy();
    m_textMesh.destroy();
    if (m_fbo)    { glDeleteFramebuffers (1, &m_fbo);    m_fbo = 0; }
    if (m_fboTex) { glDeleteTextures     (1, &m_fboTex); m_fboTex = 0; }
    if (m_rbo)    { glDeleteRenderbuffers(1, &m_rbo);    m_rbo = 0; }
}

void Renderer::abandon() {
    ResourceCache::get().abandon();
    m_worldShader.abandon();
    m_uiShader.abandon();
    m_postShader.abandon();
    m_boxMesh.abandon();
    m_sphereMesh.abandon();
    m_planeMesh.abandon();
    m_quadMesh.abandon();
    m_textMesh.abandon();
    m_fbo = m_fboTex = m_rbo = 0;
    m_fboOk = false;
    m_camera = nullptr;
}

void Renderer::beginFrame(float /*dt*/) {
    glClearColor(m_cfg.fogColor.x, m_cfg.fogColor.y, m_cfg.fogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::endFrame() {
    // Draw screen flash overlay
    if (m_flashAlpha > 0.001f) {
        drawRect(0, 0, (float)m_cfg.width, (float)m_cfg.height,
                 {m_flashColor.x, m_flashColor.y, m_flashColor.z, m_flashAlpha});
    }
}

void Renderer::updateEffects(float dt) {
    if (m_flashTimer > 0) {
        m_flashTimer -= dt;
        m_flashAlpha = m_flashTimer > 0 ? (m_flashTimer / m_flashDuration) : 0.0f;
    } else {
        m_flashAlpha = 0.0f;
    }
    if (m_blurAmount > 0) m_blurAmount = std::max(0.0f, m_blurAmount - dt * 2.0f);
}

void Renderer::flashScreen(const vec4& color, float duration) {
    m_flashColor    = color;
    m_flashDuration = duration;
    m_flashTimer    = duration;
    m_flashAlpha    = 1.0f;
}

void Renderer::setBlur   (float a) { m_blurAmount  = a; }
void Renderer::setVignette(float s) { m_vignetteStr = s; }

// ── World draw helpers ────────────────────────────────────────────────────────
void Renderer::drawMesh(const Mesh& mesh, const mat4& transform, const vec4& color) {
    if (!m_camera || !m_worldShader.ok()) return;
    float asp = (float)m_cfg.width / m_cfg.height;
    mat4 vp  = m_camera->getProjection(asp) * m_camera->getView();
    mat4 mvp = vp * transform;

    m_worldShader.use();
    m_worldShader.setMat4("uMVP",   mvp);
    m_worldShader.setMat4("uModel", transform);
    m_worldShader.setVec4("uColor", color);
    m_worldShader.setFloat("uAmbient",    m_cfg.ambientLight);
    m_worldShader.setFloat("uFogDensity", m_cfg.fogDensity);
    m_worldShader.setVec3 ("uFogColor",   m_cfg.fogColor);
    m_worldShader.setFloat("uUVScale", m_materialUVScale);
    m_worldShader.setInt("uUseTex", m_material && m_material->id ? 1 : 0);
    if (m_material && m_material->id) {
        glActiveTexture(GL_TEXTURE0);
        glBindTexture(GL_TEXTURE_2D, m_material->id);
        m_worldShader.setInt("uTex", 0);
    }
    if (m_camera)
        m_worldShader.setVec3("uCamPos", m_camera->getPosition());
    m_worldShader.setInt("uNumLights", static_cast<int>(m_lightCount));
    if (m_lightCount > 0) {
        std::array<float, 12> positions{};
        std::array<float, 12> colors{};
        std::array<float, 4> ranges{};
        for (size_t i = 0; i < m_lightCount; ++i) {
            positions[i * 3] = m_lights[i].position.x;
            positions[i * 3 + 1] = m_lights[i].position.y;
            positions[i * 3 + 2] = m_lights[i].position.z;
            colors[i * 3] = m_lights[i].color.x;
            colors[i * 3 + 1] = m_lights[i].color.y;
            colors[i * 3 + 2] = m_lights[i].color.z;
            ranges[i] = m_lights[i].range;
        }
        m_worldShader.setVec3Array("uLightPos", positions.data(), m_lightCount);
        m_worldShader.setVec3Array("uLightColor", colors.data(), m_lightCount);
        m_worldShader.setFloatArray("uLightRange", ranges.data(), m_lightCount);
    }
    mesh.draw();
}

void Renderer::addLight(const vec3& position, const vec3& color, float range) {
    if (m_lightCount >= m_lights.size() || range <= 0.0f) return;
    m_lights[m_lightCount++] = {position, color, range};
}

bool Renderer::drawModel(const std::string& assetName, const mat4& transform, const vec4& color) {
    const Mesh* mesh = ResourceCache::get().mesh(assetName);
    if (!mesh) return false;
    drawMesh(*mesh, transform, color);
    return true;
}

void Renderer::setMaterial(const std::string& texturePath, float uvScale) {
    m_material = ResourceCache::get().texture(texturePath);
    m_materialUVScale = std::max(0.01f, uvScale);
}

void Renderer::clearMaterial() {
    m_material = nullptr;
    m_materialUVScale = 1.0f;
}

void Renderer::drawBox(const vec3& pos, const vec3& scale, const vec4& color) {
    mat4 model = mat4::translate(pos.x,pos.y,pos.z) * mat4::scale(scale.x,scale.y,scale.z);
    drawMesh(m_boxMesh, model, color);
}

void Renderer::drawSphere(const vec3& pos, float radius, const vec4& color) {
    mat4 model = mat4::translate(pos.x,pos.y,pos.z) * mat4::scale(radius,radius,radius);
    drawMesh(m_sphereMesh, model, color);
}

void Renderer::drawPlane(const vec3& pos, const vec2& size, const vec4& color) {
    mat4 model = mat4::translate(pos.x,pos.y,pos.z) * mat4::scale(size.x,1,size.y);
    drawMesh(m_planeMesh, model, color);
}

// ── UI 2D draw ────────────────────────────────────────────────────────────────
void Renderer::drawRect(float x, float y, float w, float h, const vec4& color) {
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    m_uiShader.use();
    m_uiShader.setVec2 ("uOffset", {x, y});
    m_uiShader.setVec2 ("uScale",  {w, h});
    m_uiShader.setVec2 ("uScreen", {(float)m_cfg.width, (float)m_cfg.height});
    m_uiShader.setVec4 ("uColor",  color);
    m_uiShader.setInt("uUseTex", 0);
    m_uiShader.setVec4("uUV", {0, 1, 1, 0});
    m_quadMesh.draw();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

void Renderer::drawImageUV(const Texture* texture, float x, float y, float w, float h,
                           float u0, float v0, float u1, float v1, const vec4& tint) {
    if (!texture || !texture->id) {
        drawRect(x, y, w, h, tint);
        return;
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    m_uiShader.use();
    m_uiShader.setVec2("uOffset", {x, y});
    m_uiShader.setVec2("uScale", {w, h});
    m_uiShader.setVec2("uScreen", {static_cast<float>(m_cfg.width), static_cast<float>(m_cfg.height)});
    m_uiShader.setVec4("uColor", tint);
    m_uiShader.setVec4("uUV", {u0, v0, u1, v1});
    m_uiShader.setInt("uUseTex", 1);
    m_uiShader.setInt("uTex", 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, texture->id);
    m_quadMesh.draw();
    glBindTexture(GL_TEXTURE_2D, 0);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

void Renderer::drawImage(const Texture* texture, float x, float y, float w, float h,
                         const vec4& tint) {
    drawImageUV(texture, x, y, w, h, 0, 1, 1, 0, tint);
}

void Renderer::drawImageOr(const Texture* texture, float x, float y, float w, float h,
                           const vec4& tint, const vec4& fallback) {
    if (texture && texture->id) drawImage(texture, x, y, w, h, tint);
    else drawRect(x, y, w, h, fallback);
}

void Renderer::drawIcon(int cell, float x, float y, float size, const vec4& tint) {
    if (cell < 0 || cell >= 32) return;
    const Texture* atlas = ResourceCache::get().texture("ui/icons");
    if (!atlas) return;
    const float cellW = 1.0f / 8.0f;
    const float cellH = 1.0f / 4.0f;
    const float u0 = (cell % 8) * cellW;
    const float u1 = u0 + cellW;
    const float v1 = 1.0f - (cell / 8) * cellH;
    const float v0 = v1 - cellH;
    drawImageUV(atlas, x, y, size, size, u0, v0, u1, v1, tint);
}

void Renderer::drawCircle(float cx, float cy, float r, const vec4& color) {
    drawRect(cx-r, cy-r, r*2, r*2, color); // approximation
}

void Renderer::drawText(const std::string& text, float x, float y,
                        float size, const vec4& color) {
    static const uint8_t font[43][7] = {
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14}, {14,17,1,2,4,8,31},
        {30,1,1,14,1,1,30}, {2,6,10,18,31,2,2}, {31,16,16,30,1,1,30},
        {6,8,16,30,17,17,14}, {31,1,2,4,8,8,8}, {14,17,17,14,17,17,14},
        {14,17,17,15,1,2,12},
        {14,17,17,31,17,17,17}, {30,17,17,30,17,17,30},
        {14,17,16,16,16,17,14}, {30,17,17,17,17,17,30},
        {31,16,16,30,16,16,31}, {31,16,16,30,16,16,16},
        {14,17,16,23,17,17,15}, {17,17,17,31,17,17,17},
        {14,4,4,4,4,4,14}, {7,2,2,2,2,18,12},
        {17,18,20,24,20,18,17}, {16,16,16,16,16,16,31},
        {17,27,21,21,17,17,17}, {17,25,21,19,17,17,17},
        {14,17,17,17,17,17,14}, {30,17,17,30,16,16,16},
        {14,17,17,17,21,18,13}, {30,17,17,30,20,18,17},
        {15,16,16,14,1,1,30}, {31,4,4,4,4,4,4},
        {17,17,17,17,17,17,14}, {17,17,17,17,17,10,4},
        {17,17,17,21,21,21,10}, {17,17,10,4,10,17,17},
        {17,17,10,4,4,4,4}, {31,1,2,4,8,16,31},
        {14,17,19,21,25,17,14}, {4,12,4,4,4,4,14},
        {14,17,1,2,4,8,31}, {14,17,1,6,1,17,14},
        {2,6,10,18,31,2,2}, {31,16,30,1,1,17,14},
        {6,8,16,30,17,17,14}
    };
    const float scale = std::max(0.5f, static_cast<float>(m_cfg.width) / 1080.0f);
    const float glyphHeight = std::max(5.0f, size * scale);
    const float pixel = glyphHeight / 7.0f;
    const float advance = pixel * 6.0f;
    std::vector<Vertex> vertices;
    std::vector<uint32_t> indices;
    auto addGlyphRect = [&](float leftPx, float topPx, float widthPx, float heightPx) {
        const float left = 2.0f * leftPx / m_cfg.width - 1.0f;
        const float top = 2.0f * topPx / m_cfg.height - 1.0f;
        const float right = 2.0f * (leftPx + widthPx) / m_cfg.width - 1.0f;
        const float bottom = 2.0f * (topPx + heightPx) / m_cfg.height - 1.0f;
        const uint32_t base = static_cast<uint32_t>(vertices.size());
        vertices.push_back({{left, top, 0}, {0, 1, 0}, {0, 0}});
        vertices.push_back({{right, top, 0}, {1, 1, 0}, {1, 0}});
        vertices.push_back({{right, bottom, 0}, {1, 0, 0}, {1, 1}});
        vertices.push_back({{left, bottom, 0}, {0, 0, 0}, {0, 1}});
        indices.insert(indices.end(), {base, base + 1, base + 2, base, base + 2, base + 3});
    };
    auto addGlyphPixel = [&](float leftPx, float topPx, float pixelSize) {
        addGlyphRect(leftPx, topPx, pixelSize, pixelSize);
    };
    float penX = x;
    for (unsigned char ch : text) {
        if (ch == '\n') { penX = x; y += glyphHeight + pixel; continue; }
        const char c = static_cast<char>(std::toupper(ch));
        if (c == ' ') { penX += advance; continue; }
        const uint8_t* rows = nullptr;
        if (c >= 'A' && c <= 'Z') rows = font[10 + c - 'A'];
        else if (c >= '0' && c <= '9') rows = font[c - '0'];
        if (rows) {
            for (int row = 0; row < 7; ++row) {
                for (int col = 0; col < 5; ++col) {
                    if (!(rows[row] & (1u << (4 - col)))) continue;
                    addGlyphPixel(penX + col * pixel, y + row * pixel, pixel);
                }
            }
        } else if (c == ':' || c == '.') {
            addGlyphPixel(penX + 2 * pixel, y + pixel, pixel);
            addGlyphPixel(penX + 2 * pixel, y + 5 * pixel, pixel);
        } else if (c == '-' || c == '_') {
            addGlyphRect(penX, y + 3 * pixel, 5 * pixel, pixel);
        } else if (c == '!' || c == '\'') {
            addGlyphRect(penX + 2 * pixel, y, pixel, 4 * pixel);
            addGlyphPixel(penX + 2 * pixel, y + 6 * pixel, pixel);
        } else if (c == '/') {
            for (int i = 0; i < 5; ++i) addGlyphPixel(penX + (4 - i) * pixel, y + i * pixel, pixel);
        }
        penX += advance;
    }
    if (indices.empty()) return;

    m_textMesh.upload(vertices, indices, GL_STREAM_DRAW);
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    m_uiShader.use();
    m_uiShader.setVec2("uOffset", {0, 0});
    m_uiShader.setVec2("uScale", {static_cast<float>(m_cfg.width), static_cast<float>(m_cfg.height)});
    m_uiShader.setVec2("uScreen", {static_cast<float>(m_cfg.width), static_cast<float>(m_cfg.height)});
    m_uiShader.setVec4("uColor", color);
    m_uiShader.setInt("uUseTex", 0);
    m_textMesh.draw();
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
}

} // namespace TheWarden
