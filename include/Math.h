#pragma once
#include <cmath>
#include <algorithm>

namespace TheWarden {

// ── vec2 ──────────────────────────────────────────────────────────────────────
struct vec2 {
    float x = 0, y = 0;
    vec2() = default;
    vec2(float x, float y) : x(x), y(y) {}
    vec2 operator+(const vec2& o) const { return {x+o.x, y+o.y}; }
    vec2 operator-(const vec2& o) const { return {x-o.x, y-o.y}; }
    vec2 operator*(float s)       const { return {x*s,   y*s};   }
    float length() const { return std::sqrt(x*x + y*y); }
    vec2  normalized() const {
        float l = length();
        return l > 0.0001f ? vec2{x/l, y/l} : vec2{};
    }
};

// ── vec3 ──────────────────────────────────────────────────────────────────────
struct vec3 {
    float x = 0, y = 0, z = 0;
    vec3() = default;
    vec3(float x, float y, float z) : x(x), y(y), z(z) {}
    vec3 operator+(const vec3& o) const { return {x+o.x, y+o.y, z+o.z}; }
    vec3 operator-(const vec3& o) const { return {x-o.x, y-o.y, z-o.z}; }
    vec3 operator*(float s)       const { return {x*s,   y*s,   z*s};   }
    vec3 operator-()              const { return {-x, -y, -z}; }
    float dot(const vec3& o)  const { return x*o.x + y*o.y + z*o.z; }
    vec3  cross(const vec3& o) const {
        return { y*o.z - z*o.y, z*o.x - x*o.z, x*o.y - y*o.x };
    }
    float length() const { return std::sqrt(x*x + y*y + z*z); }
    vec3  normalized() const {
        float l = length();
        return l > 0.0001f ? vec3{x/l, y/l, z/l} : vec3{};
    }
};

// ── vec4 ──────────────────────────────────────────────────────────────────────
struct vec4 {
    float x = 0, y = 0, z = 0, w = 1;
    vec4() = default;
    vec4(float x, float y, float z, float w) : x(x), y(y), z(z), w(w) {}
    vec4(const vec3& v, float w) : x(v.x), y(v.y), z(v.z), w(w) {}
};

// ── mat4 (column-major, matches GLSL) ────────────────────────────────────────
struct mat4 {
    float m[16] = {};

    mat4() { identity(); }

    void identity() {
        for (int i = 0; i < 16; ++i) m[i] = 0.0f;
        m[0] = m[5] = m[10] = m[15] = 1.0f;
    }

    const float* data() const { return m; }

    mat4 operator*(const mat4& o) const {
        mat4 r;
        for (int col = 0; col < 4; ++col)
            for (int row = 0; row < 4; ++row) {
                r.m[col*4+row] = 0;
                for (int k = 0; k < 4; ++k)
                    r.m[col*4+row] += m[k*4+row] * o.m[col*4+k];
            }
        return r;
    }

    static mat4 translate(float tx, float ty, float tz) {
        mat4 r;
        r.m[12] = tx; r.m[13] = ty; r.m[14] = tz;
        return r;
    }

    static mat4 scale(float sx, float sy, float sz) {
        mat4 r;
        r.m[0] = sx; r.m[5] = sy; r.m[10] = sz;
        return r;
    }

    static mat4 rotateY(float rad) {
        mat4 r;
        float c = std::cos(rad), s = std::sin(rad);
        r.m[0]  =  c; r.m[8]  = s;
        r.m[2]  = -s; r.m[10] = c;  // wait, column-major
        // col0: (c,0,-s,0), col2: (s,0,c,0)
        r.m[0]=c;  r.m[1]=0;  r.m[2]=-s; r.m[3]=0;
        r.m[4]=0;  r.m[5]=1;  r.m[6]=0;  r.m[7]=0;
        r.m[8]=s;  r.m[9]=0;  r.m[10]=c; r.m[11]=0;
        r.m[12]=0; r.m[13]=0; r.m[14]=0; r.m[15]=1;
        return r;
    }

    static mat4 rotateX(float rad) {
        mat4 r; float c = std::cos(rad), s = std::sin(rad);
        r.m[5] = c; r.m[6] = s; r.m[9] = -s; r.m[10] = c;
        return r;
    }

    static mat4 rotateZ(float rad) {
        mat4 r; float c = std::cos(rad), s = std::sin(rad);
        r.m[0] = c; r.m[1] = s; r.m[4] = -s; r.m[5] = c;
        return r;
    }

    // Columns are the given basis vectors + translation (model -> world).
    static mat4 fromBasis(const vec3& x, const vec3& y, const vec3& z, const vec3& t) {
        mat4 r;
        r.m[0]=x.x; r.m[1]=x.y; r.m[2]=x.z;   r.m[3]=0;
        r.m[4]=y.x; r.m[5]=y.y; r.m[6]=y.z;   r.m[7]=0;
        r.m[8]=z.x; r.m[9]=z.y; r.m[10]=z.z;  r.m[11]=0;
        r.m[12]=t.x; r.m[13]=t.y; r.m[14]=t.z; r.m[15]=1;
        return r;
    }

    static mat4 perspective(float fovY, float aspect, float nearZ, float farZ) {
        mat4 r;
        float f = 1.0f / std::tan(fovY * 0.5f);
        float nf = 1.0f / (nearZ - farZ);
        r.m[0]  = f / aspect;
        r.m[5]  = f;
        r.m[10] = (farZ + nearZ) * nf;
        r.m[11] = -1.0f;
        r.m[14] = 2.0f * farZ * nearZ * nf;
        r.m[15] = 0.0f;
        return r;
    }

    static mat4 lookAt(vec3 eye, vec3 center, vec3 up) {
        vec3 f = (center - eye).normalized();
        vec3 r = f.cross(up).normalized();
        vec3 u = r.cross(f);
        mat4 res;
        res.m[0]=r.x; res.m[4]=r.y; res.m[8]=r.z;  res.m[12]=-r.dot(eye);
        res.m[1]=u.x; res.m[5]=u.y; res.m[9]=u.z;  res.m[13]=-u.dot(eye);
        res.m[2]=-f.x;res.m[6]=-f.y;res.m[10]=-f.z;res.m[14]=f.dot(eye);
        res.m[3]=0;   res.m[7]=0;   res.m[11]=0;   res.m[15]=1;
        return res;
    }
};

constexpr float PI = 3.14159265358979323846f;
inline float toRad(float deg) { return deg * PI / 180.0f; }
inline float toDeg(float rad) { return rad * 180.0f / PI; }
inline float lerp(float a, float b, float t) { return a + (b-a)*t; }
inline float clamp(float v, float lo, float hi) { return std::max(lo, std::min(hi, v)); }

} // namespace TheWarden
