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
precision highp float;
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
uniform vec3  uCamDir;
uniform float uInvGamma;
uniform sampler2D uTex;
uniform int   uMapMode;     // 0 flat colour, 1 world-projected texture, 2 mesh-UV texture
uniform float uUVScale;
uniform float uTexGain;
uniform float uEmissive;
uniform int   uFlash;
out vec4 fragColor;
void main(){
    vec3 n = normalize(vNormal);
    vec3 diff = vec3(0.0);
    for(int i=0;i<4;i++){
        if(i>=uNumLights) break;
        vec3 ld  = uLightPos[i] - vWorldPos;
        float d  = length(ld);
        float att= clamp(1.0-d/uLightRange[i], 0.0, 1.0);
        att *= att;
        float nd = max(dot(n, normalize(ld)), 0.0);
        diff    += uLightColor[i] * nd * att;
    }
    // Camera-mounted flashlight cone (only when the player owns the flashlight)
    if(uFlash != 0){
        vec3 fl = uCamPos - vWorldPos;
        float fd = length(fl);
        vec3 fdir = fl / max(fd, 0.001);
        float cone = smoothstep(0.80, 0.94, dot(-fdir, uCamDir));
        float fa = clamp(1.0 - fd/20.0, 0.0, 1.0);
        diff += vec3(1.0, 0.95, 0.80) * max(dot(n, fdir), 0.15) * cone * fa * fa * 2.2;
    }
    vec3 baseCol = uColor.rgb;
    if(uMapMode != 0){
        vec2 uv = vUV;
        vec3 tint = uColor.rgb;
        if(uMapMode == 1){
            vec3 a = abs(n);
            uv = (a.y >= a.x && a.y >= a.z) ? vWorldPos.xz : ((a.x > a.z) ? vWorldPos.zy : vWorldPos.xy);
            uv *= uUVScale;
            float m = max(max(tint.r, tint.g), max(tint.b, 0.001));
            tint = mix(vec3(1.0), tint / m, 0.55);       // keep each room's colour mood
        }
        vec3 t = texture(uTex, uv).rgb;
        baseCol = t * t * tint * uTexGain;               // textures are authored in display space -> linearise
    }
    vec3 lit     = baseCol * (uAmbient + diff + uEmissive);
    // Fog
    float fd  = length(uCamPos - vWorldPos);
    float fog = 1.0 - exp(-uFogDensity * fd);
    // Gamma-encode the lit surface colour only; the fog colour is already an
    // output (display) colour, so distant geometry fades to the authored dark
    // fog instead of to a brightened grey.
    vec3 encoded = pow(max(lit, vec3(0.0)), vec3(uInvGamma));
    vec3 final   = mix(encoded, uFogColor, clamp(fog,0.0,1.0));
    fragColor  = vec4(final, uColor.a);
}
)GLSL";

// Fallback world shader: no arrays, no loops, no lights, mediump only.  Used if
// the main shader fails to compile/link on a strict driver, so a basic lit
// scene is still visible.
static const char* SIMPLE_VERT = R"GLSL(#version 300 es
layout(location=0) in vec3 aPos;
layout(location=1) in vec3 aNorm;
uniform mat4 uMVP;
uniform mat4 uModel;
out vec3 vNormal;
void main(){
    vNormal = mat3(uModel) * aNorm;
    gl_Position = uMVP * vec4(aPos, 1.0);
}
)GLSL";

static const char* SIMPLE_FRAG = R"GLSL(#version 300 es
precision mediump float;
in vec3 vNormal;
uniform vec4 uColor;
out vec4 fragColor;
void main(){
    float l = 0.25 + 0.75 * max(dot(normalize(vNormal), normalize(vec3(0.3, 1.0, 0.5))), 0.0);
    fragColor = vec4(clamp(uColor.rgb * l * 3.0, 0.0, 1.0), uColor.a);
}
)GLSL";

static const char* UI_VERT = R"GLSL(#version 300 es
layout(location=0) in vec2 aPos;
layout(location=2) in vec2 aUV;   // Vertex::texCoord (location 1 is the normal)
uniform vec2 uOffset;
uniform vec2 uScale;
uniform vec2 uScreen;
uniform vec4 uUV;           // u0,v0,u1,v1 sub-rectangle for textured quads
out vec2 vUV;
void main(){
    // The shared quad spans -1..1; drawRect(x,y,w,h) expects a rectangle whose
    // top-left corner is (x,y) and whose size is (w,h), in pixels.
    vec2 q = aPos * 0.5 + 0.5;
    vec2 p = (q * uScale + uOffset) / uScreen * 2.0 - 1.0;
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
void main(){ fragColor = (uUseTex != 0) ? uColor * texture(uTex, vUV) : uColor; }
)GLSL";

// ── Diagnostics ───────────────────────────────────────────────────────────────
// Logs (at most 16 times in total) any pending GL error, tagged with `where`.
static void logGLErrors(const char* where) {
    static int budget = 16;
    for (GLenum e = glGetError(); e != GL_NO_ERROR && budget > 0; e = glGetError(), --budget)
        LOGE("GL error 0x%04x after %s", e, where);
}

// ── Renderer impl ─────────────────────────────────────────────────────────────
Renderer::~Renderer() { if (m_ready) shutdown(); }

bool Renderer::init(const RenderConfig& cfg) {
    m_cfg = cfg;
    m_ready = false;
    m_lastError.clear();
    resetUICanvas();
    LOGI("GL_VENDOR=%s GL_RENDERER=%s GL_VERSION=%s",
         (const char*)glGetString(GL_VENDOR), (const char*)glGetString(GL_RENDERER),
         (const char*)glGetString(GL_VERSION));
    glViewport(0, 0, cfg.width, cfg.height);
    glEnable(GL_DEPTH_TEST);
    glDepthFunc(GL_LESS);
    glEnable(GL_CULL_FACE);
    glCullFace(GL_BACK);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

    if (!initShaders()) return false;
    if (!initFBO())     return false;

    // Mesh is move-only; these are move-assignments (see Mesh.h).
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

    if (!m_boxMesh.ok() || !m_sphereMesh.ok() || !m_planeMesh.ok() || !m_quadMesh.ok()) {
        m_lastError = "Mesh upload failed (VAO/VBO/EBO)";
        LOGE("Renderer: mesh upload failed");
        logGLErrors("mesh upload");
        return false;
    }
    logGLErrors("Renderer::init");
    m_ready = true;
    LOGI("Renderer initialised %d x %d", cfg.width, cfg.height);
    return true;
}

void Renderer::resize(int width, int height) {
    if (width <= 0 || height <= 0) return;
    m_cfg.width  = width;
    m_cfg.height = height;
    resetUICanvas();
    glViewport(0, 0, width, height);
}

void Renderer::abandon() {
    m_worldShader.abandon();
    m_uiShader.abandon();
    m_postShader.abandon();
    m_boxMesh.abandon(); m_sphereMesh.abandon(); m_planeMesh.abandon(); m_quadMesh.abandon();
    ResourceCache::get().abandon();
    clearMaterial();
    m_fbo = m_fboTex = m_rbo = 0;
    m_fboOk = false;
    m_ready = false;
}

void Renderer::setLights(const PointLight* lights, int n) {
    m_lightCount = 0;
    for (int i = 0; lights && i < n && i < MAX_ROOM_LIGHTS; ++i) m_lights[m_lightCount++] = lights[i];
}

bool Renderer::initShaders() {
    m_simpleWorld = false;
    if (!m_worldShader.load(WORLD_VERT, WORLD_FRAG)) {
        LOGE("Main world shader failed -- trying simple fallback shader");
        if (!m_worldShader.load(SIMPLE_VERT, SIMPLE_FRAG)) {
            m_lastError = "World shader (main and fallback) failed to compile/link";
            LOGE("%s", m_lastError.c_str());
            return false;
        }
        m_simpleWorld = true;
        m_lastError = "Main world shader failed on this GPU; using simple fallback shader (see logcat)";
    }
    if (!m_uiShader.load(UI_VERT, UI_FRAG)) {
        m_lastError = "UI shader failed to compile/link";
        LOGE("%s", m_lastError.c_str());
        return false;
    }
    return true;
}

bool Renderer::initFBO() {
    // NOTE: the post-process FBO is currently never rendered into (no
    // renderPostProcess implementation exists); it is kept for the planned
    // blur/vignette pass and is simply allocated at the initial surface size.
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
    m_ready = false;
    ResourceCache::get().release();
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
    // Re-assert per-frame state so a new EGL surface / lost state can't leave
    // us with a stale viewport or disabled depth test.
    resetUICanvas();
    glViewport(0, 0, m_cfg.width, m_cfg.height);
    glEnable(GL_DEPTH_TEST);
    glEnable(GL_CULL_FACE);
    glEnable(GL_BLEND);
    glDepthMask(GL_TRUE);
    glClearColor(m_cfg.fogColor.x, m_cfg.fogColor.y, m_cfg.fogColor.z, 1.0f);
    glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
}

void Renderer::endFrame() {
    // Draw screen flash overlay
    if (m_flashAlpha > 0.001f) {
        drawRect(0, 0, (float)m_cfg.width, (float)m_cfg.height,
                 {m_flashColor.x, m_flashColor.y, m_flashColor.z, m_flashAlpha});
    }
    logGLErrors("frame");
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
    mat4 mvp = m_vp * transform;

    m_worldShader.use();
    m_worldShader.setMat4("uMVP",   mvp);
    m_worldShader.setMat4("uModel", transform);
    m_worldShader.setVec4("uColor", color);
    m_worldShader.setFloat("uAmbient",    m_cfg.ambientLight);
    m_worldShader.setFloat("uFogDensity", m_cfg.fogDensity);
    m_worldShader.setVec3 ("uFogColor",   m_cfg.fogColor);
    if (m_camera)
        m_worldShader.setVec3("uCamPos", m_camera->getPosition());
    m_worldShader.setFloat("uInvGamma", m_cfg.gamma > 0.01f ? 1.0f / m_cfg.gamma : 1.0f);
    if (!m_simpleWorld) {
        const bool tex = m_matTex && m_matTex->ok() && m_matMode != MapMode::NONE;
        m_worldShader.setInt  ("uMapMode", tex ? (int)m_matMode : 0);
        if (tex) {
            glActiveTexture(GL_TEXTURE0);
            glBindTexture(GL_TEXTURE_2D, m_matTex->id);
            m_worldShader.setInt  ("uTex", 0);
            m_worldShader.setFloat("uUVScale", m_uvScale);
            m_worldShader.setFloat("uTexGain", m_texGain);
        }
        m_worldShader.setFloat("uEmissive", m_emissive);
        m_worldShader.setInt  ("uFlash", m_flashlight ? 1 : 0);
        if (m_camera) m_worldShader.setVec3("uCamDir", m_camera->getForward());
    }

    // Room lights + camera glow (max 4 in the shader)
    float lp[12] = {}, lc[12] = {}, lr[4] = {1,1,1,1};
    int n = 0;
    for (int i = 0; i < m_lightCount && n < 4; ++i, ++n) {
        const PointLight& L = m_lights[i];
        lp[n*3+0] = L.pos.x;   lp[n*3+1] = L.pos.y;   lp[n*3+2] = L.pos.z;
        lc[n*3+0] = L.color.x; lc[n*3+1] = L.color.y; lc[n*3+2] = L.color.z;
        lr[n] = L.range > 0.1f ? L.range : 0.1f;
    }
    if (m_cfg.playerGlow > 0.0f && n < 4) {
        vec3 cp = m_camera->getPosition();
        lp[n*3+0] = cp.x; lp[n*3+1] = cp.y; lp[n*3+2] = cp.z;
        lc[n*3+0] = 1.0f * m_cfg.playerGlow; lc[n*3+1] = 0.9f * m_cfg.playerGlow; lc[n*3+2] = 0.75f * m_cfg.playerGlow;
        lr[n] = m_cfg.playerGlowRange;
        ++n;
    }
    m_worldShader.setInt("uNumLights", n);
    m_worldShader.setVec3Array ("uLightPos",   lp, 4);
    m_worldShader.setVec3Array ("uLightColor", lc, 4);
    m_worldShader.setFloatArray("uLightRange", lr, 4);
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
    // The plane mesh is single-sided (its triangles face -Y while its normals
    // point +Y) and the same mesh is used for floors (seen from above) and
    // ceilings (seen from below), so draw it without back-face culling.
    mat4 model = mat4::translate(pos.x,pos.y,pos.z) * mat4::scale(size.x,1,size.y);
    glDisable(GL_CULL_FACE);
    drawMesh(m_planeMesh, model, color);
    glEnable(GL_CULL_FACE);
}

void Renderer::setMaterial(const Texture* tex, MapMode mode, float uvScale, float gain) {
    m_matTex = tex; m_matMode = (tex && tex->ok()) ? mode : MapMode::NONE; m_uvScale = uvScale; m_texGain = gain;
}

void Renderer::drawViewModel(const Mesh& mesh, const mat4& transform, const vec4& color) {
    glClear(GL_DEPTH_BUFFER_BIT);          // never clip into walls
    drawMesh(mesh, transform, color);
}

// ── UI 2D draw ────────────────────────────────────────────────────────────────
void Renderer::drawRect(float x, float y, float w, float h, const vec4& color) {
    // Screen-space quad.  Culling must be off: the y-flip in UI_VERT reverses
    // the quad's winding, so with GL_CULL_FACE enabled every UI rectangle was
    // discarded (this alone made the whole menu/HUD invisible).
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    m_uiShader.use();
    m_uiShader.setVec2 ("uOffset", {x*m_uiS+m_uiOX, y*m_uiS+m_uiOY});
    m_uiShader.setVec2 ("uScale",  {w*m_uiS, h*m_uiS});
    m_uiShader.setVec2 ("uScreen", {(float)m_cfg.width, (float)m_cfg.height});
    m_uiShader.setVec4 ("uColor",  color);
    m_uiShader.setInt  ("uUseTex", 0);
    m_uiShader.setVec4 ("uUV",     {0, 0, 1, 1});
    m_quadMesh.draw();
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawImage(const Texture* tex, float x, float y, float w, float h, const vec4& tint,
                         float u0, float v0, float u1, float v1) {
    if (!tex || !tex->ok()) { drawRect(x, y, w, h, tint); return; }
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    m_uiShader.use();
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex->id);
    m_uiShader.setInt  ("uTex",    0);
    m_uiShader.setInt  ("uUseTex", 1);
    m_uiShader.setVec4 ("uUV",     {u0, v0, u1, v1});
    m_uiShader.setVec2 ("uOffset", {x*m_uiS+m_uiOX, y*m_uiS+m_uiOY});
    m_uiShader.setVec2 ("uScale",  {w*m_uiS, h*m_uiS});
    m_uiShader.setVec2 ("uScreen", {(float)m_cfg.width, (float)m_cfg.height});
    m_uiShader.setVec4 ("uColor",  tint);
    m_quadMesh.draw();
    m_uiShader.setInt  ("uUseTex", 0);
    m_uiShader.setVec4 ("uUV",     {0, 0, 1, 1});
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

void Renderer::drawImageOr(const Texture* tex, float x, float y, float w, float h, const vec4& tint,
                           const vec4& fallback, float u0, float v0, float u1, float v1) {
    if (tex && tex->ok()) drawImage(tex, x, y, w, h, tint, u0, v0, u1, v1);
    else                  drawRect(x, y, w, h, fallback);
}

void Renderer::drawIcon(int cell, float x, float y, float size, const vec4& tint) {
    const Texture* t = ResourceCache::get().texture("ui/icons");
    if (!t || cell < 0 || cell > 31) return;                   // optional decoration: nothing if missing
    const float cw = 1.0f / 8.0f, ch = 1.0f / 4.0f;
    const float u = (cell % 8) * cw, v = (cell / 8) * ch;
    drawImage(t, x, y, size, size, tint, u + 0.002f, v + 0.004f, u + cw - 0.002f, v + ch - 0.004f);
}

void Renderer::drawCircle(float cx, float cy, float r, const vec4& color) {
    drawRect(cx-r, cy-r, r*2, r*2, color); // approximation
}

// ── Text: built-in 5x7 bitmap font, drawn as merged pixel runs ────────────────
// (no font asset is required; keeps text readable even with an empty assets/).
struct Glyph { char c; unsigned char rows[7]; };
static const Glyph GLYPHS[] = {
 {'A',{0x0E,0x11,0x11,0x1F,0x11,0x11,0x11}},{'B',{0x1E,0x11,0x11,0x1E,0x11,0x11,0x1E}},
 {'C',{0x0E,0x11,0x10,0x10,0x10,0x11,0x0E}},{'D',{0x1E,0x11,0x11,0x11,0x11,0x11,0x1E}},
 {'E',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x1F}},{'F',{0x1F,0x10,0x10,0x1E,0x10,0x10,0x10}},
 {'G',{0x0E,0x11,0x10,0x17,0x11,0x11,0x0F}},{'H',{0x11,0x11,0x11,0x1F,0x11,0x11,0x11}},
 {'I',{0x0E,0x04,0x04,0x04,0x04,0x04,0x0E}},{'J',{0x07,0x02,0x02,0x02,0x02,0x12,0x0C}},
 {'K',{0x11,0x12,0x14,0x18,0x14,0x12,0x11}},{'L',{0x10,0x10,0x10,0x10,0x10,0x10,0x1F}},
 {'M',{0x11,0x1B,0x15,0x15,0x11,0x11,0x11}},{'N',{0x11,0x19,0x15,0x13,0x11,0x11,0x11}},
 {'O',{0x0E,0x11,0x11,0x11,0x11,0x11,0x0E}},{'P',{0x1E,0x11,0x11,0x1E,0x10,0x10,0x10}},
 {'Q',{0x0E,0x11,0x11,0x11,0x15,0x12,0x0D}},{'R',{0x1E,0x11,0x11,0x1E,0x14,0x12,0x11}},
 {'S',{0x0F,0x10,0x10,0x0E,0x01,0x01,0x1E}},{'T',{0x1F,0x04,0x04,0x04,0x04,0x04,0x04}},
 {'U',{0x11,0x11,0x11,0x11,0x11,0x11,0x0E}},{'V',{0x11,0x11,0x11,0x11,0x11,0x0A,0x04}},
 {'W',{0x11,0x11,0x11,0x15,0x15,0x15,0x0A}},{'X',{0x11,0x11,0x0A,0x04,0x0A,0x11,0x11}},
 {'Y',{0x11,0x11,0x0A,0x04,0x04,0x04,0x04}},{'Z',{0x1F,0x01,0x02,0x04,0x08,0x10,0x1F}},
 {'0',{0x0E,0x11,0x13,0x15,0x19,0x11,0x0E}},{'1',{0x04,0x0C,0x04,0x04,0x04,0x04,0x0E}},
 {'2',{0x0E,0x11,0x01,0x02,0x04,0x08,0x1F}},{'3',{0x1E,0x01,0x01,0x0E,0x01,0x01,0x1E}},
 {'4',{0x02,0x06,0x0A,0x12,0x1F,0x02,0x02}},{'5',{0x1F,0x10,0x1E,0x01,0x01,0x11,0x0E}},
 {'6',{0x06,0x08,0x10,0x1E,0x11,0x11,0x0E}},{'7',{0x1F,0x01,0x02,0x04,0x08,0x08,0x08}},
 {'8',{0x0E,0x11,0x11,0x0E,0x11,0x11,0x0E}},{'9',{0x0E,0x11,0x11,0x0F,0x01,0x02,0x0C}},
 {'.',{0,0,0,0,0,0x06,0x06}},{',',{0,0,0,0,0x06,0x04,0x08}},{':',{0,0x06,0x06,0,0x06,0x06,0}},
 {'!',{0x04,0x04,0x04,0x04,0x04,0,0x04}},{'?',{0x0E,0x11,0x01,0x02,0x04,0,0x04}},
 {'-',{0,0,0,0x1F,0,0,0}},{'\'',{0x04,0x04,0x08,0,0,0,0}},{'/',{0x01,0x02,0x02,0x04,0x08,0x08,0x10}},
 {'%',{0x19,0x1A,0x02,0x04,0x08,0x0B,0x13}},{'(',{0x02,0x04,0x08,0x08,0x08,0x04,0x02}},
 {')',{0x08,0x04,0x02,0x02,0x02,0x04,0x08}},{'+',{0,0x04,0x04,0x1F,0x04,0x04,0}},
 {'_',{0,0,0,0,0,0,0x1F}},{'[',{0x0E,0x08,0x08,0x08,0x08,0x08,0x0E}},{']',{0x0E,0x02,0x02,0x02,0x02,0x02,0x0E}},
};

static const unsigned char* glyphRows(char c) {
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    if (c == '"') c = '\'';
    for (const Glyph& g : GLYPHS) if (g.c == c) return g.rows;
    return nullptr;
}

float Renderer::textWidth(const std::string& text, float size) const {
    int n = 0;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch >= 0x80) { if (ch == 0xE2) { ++n; i += 2; } continue; }
        ++n;
    }
    return n * 6.0f * size / 7.0f;
}

int Renderer::drawTextWrapped(const std::string& text, float x, float y, float maxW, float size,
                              const vec4& color, float lineGap) {
    std::string line, word;
    int lines = 0;
    float yy = y;
    auto flush = [&]() { if (!line.empty()) { drawText(line, x, yy, size, color); yy += size * lineGap; ++lines; line.clear(); } };
    auto addWord = [&]() {
        if (word.empty()) return;
        std::string t = line.empty() ? word : line + " " + word;
        if (!line.empty() && textWidth(t, size) > maxW) { flush(); line = word; }
        else line = t;
        word.clear();
    };
    for (char c : text) {
        if (c == '\n') { addWord(); flush(); }
        else if (c == ' ') addWord();
        else word += c;
    }
    addWord(); flush();
    return lines;
}

void Renderer::drawBlobShadow(const vec3& g, float radius, float alpha) {
    if (!m_worldShader.ok() || !m_camera) return;
    // Flattened sphere just above the floor, drawn with blending; depth write is left on
    // (it sits on the floor so nothing is hidden by it).
    const Texture* t = m_matTex; MapMode mm = m_matMode; float em = m_emissive;
    clearMaterial();
    mat4 model = mat4::translate(g.x, g.y + 0.015f, g.z) * mat4::scale(radius, 0.01f, radius);
    glDepthMask(GL_FALSE);
    drawMesh(m_sphereMesh, model, {0.0f, 0.0f, 0.0f, alpha});
    glDepthMask(GL_TRUE);
    m_matTex = t; m_matMode = mm; m_emissive = em;
}

bool Renderer::sphereVisible(const vec3& c, float radius) const {
    if (!m_camera) return true;
    // Clip-space test of the centre against the view-projection, widened by the radius.
    const float* m = m_vp.data();      // column-major 4x4
    float x = m[0]*c.x + m[4]*c.y + m[8]*c.z  + m[12];
    float y = m[1]*c.x + m[5]*c.y + m[9]*c.z  + m[13];
    float z = m[2]*c.x + m[6]*c.y + m[10]*c.z + m[14];
    float w = m[3]*c.x + m[7]*c.y + m[11]*c.z + m[15];
    float rr = radius * (std::fabs(m[0]) + std::fabs(m[5]) + 1.0f);   // loose, conservative
    if (w < -radius) return false;                                    // behind the camera
    return !(x > w + rr || x < -w - rr || y > w + rr || y < -w - rr || z > w + radius);
}

void Renderer::drawText(const std::string& text, float x, float y,
                        float size, const vec4& color) {
    if (text.empty() || !m_uiShader.ok()) return;
    // `size` is the glyph height in UI units (see setUIScale / setUIFit).
    const float px = size / 7.0f;            // size of one font pixel (UI units)
    if (px * m_uiS < 0.5f) return;

    glDisable(GL_DEPTH_TEST);
    glDisable(GL_CULL_FACE);
    m_uiShader.use();
    m_uiShader.setVec2("uScreen", {(float)m_cfg.width, (float)m_cfg.height});
    m_uiShader.setVec4("uColor", color);
    m_uiShader.setInt ("uUseTex", 0);
    m_uiShader.setVec4("uUV", {0, 0, 1, 1});

    float cx = x;
    for (size_t i = 0; i < text.size(); ++i) {
        unsigned char ch = (unsigned char)text[i];
        if (ch >= 0x80) {                    // UTF-8: draw em-dash as '-', skip the rest
            if (ch == 0xE2) { const unsigned char* r = glyphRows('-');
                for (int row = 0; row < 7; ++row) if (r[row]) {
                    m_uiShader.setVec2("uOffset", {cx*m_uiS+m_uiOX, (y + row*px)*m_uiS+m_uiOY});
                    m_uiShader.setVec2("uScale", {5*px*m_uiS, px*m_uiS}); m_quadMesh.draw(); }
                cx += 6*px; i += 2; }
            continue;
        }
        const unsigned char* r = glyphRows((char)ch);
        if (r) {
            for (int row = 0; row < 7; ++row) {
                int bits = r[row], col = 0;
                while (col < 5) {            // merge horizontal runs into one quad
                    if (!(bits & (0x10 >> col))) { ++col; continue; }
                    int start = col;
                    while (col < 5 && (bits & (0x10 >> col))) ++col;
                    m_uiShader.setVec2("uOffset", {(cx + start*px)*m_uiS+m_uiOX, (y + row*px)*m_uiS+m_uiOY});
                    m_uiShader.setVec2("uScale",  {(col-start)*px*m_uiS, px*m_uiS});
                    m_quadMesh.draw();
                }
            }
        }
        cx += 6*px;
    }
    glEnable(GL_CULL_FACE);
    glEnable(GL_DEPTH_TEST);
}

} // namespace TheWarden
