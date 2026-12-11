#include "Renderer.h"
#include "Logger.h"
#include <cstring>
#include <cmath>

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
out vec2 vUV;
void main(){
    vec2 p = (aPos * uScale + uOffset) / uScreen * 2.0 - 1.0;
    p.y = -p.y;
    gl_Position = vec4(p, 0.0, 1.0);
    vUV = aUV;
}
)GLSL";

static const char* UI_FRAG = R"GLSL(#version 300 es
precision mediump float;
in vec2 vUV;
uniform vec4 uColor;
out vec4 fragColor;
void main(){ fragColor = uColor; }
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
        {{-1,-1,0},{0,0,1},{0,0}},
        {{ 1,-1,0},{0,0,1},{1,0}},
        {{ 1, 1,0},{0,0,1},{1,1}},
        {{-1, 1,0},{0,0,1},{0,1}},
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
    m_worldShader.destroy();
    m_uiShader.destroy();
    m_boxMesh.destroy();
    m_sphereMesh.destroy();
    m_planeMesh.destroy();
    m_quadMesh.destroy();
    if (m_fbo)    { glDeleteFramebuffers (1, &m_fbo);    m_fbo = 0; }
    if (m_fboTex) { glDeleteTextures     (1, &m_fboTex); m_fboTex = 0; }
    if (m_rbo)    { glDeleteRenderbuffers(1, &m_rbo);    m_rbo = 0; }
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
    if (m_camera)
        m_worldShader.setVec3("uCamPos", m_camera->getPosition());
    m_worldShader.setInt("uNumLights", 0);
    mesh.draw();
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
    // Simple full-screen quad with scissor
    glDisable(GL_DEPTH_TEST);
    m_uiShader.use();
    m_uiShader.setVec2 ("uOffset", {x, y});
    m_uiShader.setVec2 ("uScale",  {w, h});
    m_uiShader.setVec2 ("uScreen", {(float)m_cfg.width, (float)m_cfg.height});
    m_uiShader.setVec4 ("uColor",  color);
    m_quadMesh.draw();
    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawCircle(float cx, float cy, float r, const vec4& color) {
    drawRect(cx-r, cy-r, r*2, r*2, color); // approximation
}

void Renderer::drawText(const std::string& /*text*/, float x, float y,
                        float /*size*/, const vec4& color) {
    // Placeholder — draws a small colored bar where text would be
    drawRect(x, y, 80.0f, 14.0f, color);
}

} // namespace TheWarden
