#include "pk/batch.h"

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "pk/gl.h"
#include "pk/shader.h"
#include "stb_image.h"

namespace pk {

// ---------------------------------------------------------------- Texture

Texture& Texture::operator=(Texture&& o) noexcept {
    if (this != &o) {
        if (id) glDeleteTextures(1, &id);
        id = o.id; w = o.w; h = o.h; flip_y = o.flip_y; premultiplied = o.premultiplied;
        o.id = 0;
    }
    return *this;
}

Texture::~Texture() {
    if (id && glDeleteTextures) glDeleteTextures(1, &id);
}

Texture Texture::from_rgba(const uint8_t* rgba, int w, int h, bool nearest, bool mipmaps) {
    Texture t;
    t.w = w;
    t.h = h;
    glGenTextures(1, &t.id);
    glBindTexture(GL_TEXTURE_2D, t.id);
    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba);
    GLint f = nearest ? GL_NEAREST : GL_LINEAR;
    if (mipmaps && rgba) glGenerateMipmap(GL_TEXTURE_2D);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, mipmaps && rgba ? GL_LINEAR_MIPMAP_LINEAR : f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, f);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    return t;
}

Texture Texture::from_png(const std::string& path, bool nearest) {
    int w = 0, h = 0, n = 0;
    unsigned char* px = stbi_load(path.c_str(), &w, &h, &n, 4);
    if (!px) {
        std::fprintf(stderr, "pk: can't read %s (%s)\n", path.c_str(), stbi_failure_reason());
        return Texture();
    }
    Texture t = from_rgba(px, w, h, nearest);
    stbi_image_free(px);
    return t;
}

// ---------------------------------------------------------------- Batch

static const char* VS = R"(
in vec2 a_pos;
in vec2 a_uv;
in vec4 a_col;
uniform vec4 u_scale;   // pixels -> clip space: xy scale, zw offset
out vec2 v_uv;
out vec4 v_col;
void main() {
    v_uv = a_uv;
    v_col = a_col;
    gl_Position = vec4(a_pos * u_scale.xy + u_scale.zw, 0.0, 1.0);
}
)";

static const char* FS = R"(
in vec2 v_uv;
in vec4 v_col;
uniform sampler2D u_tex;
out vec4 o_color;
void main() { o_color = texture(u_tex, v_uv) * v_col; }
)";

Batch::Batch() {
    std::string err;
    const char* attrs[] = {"a_pos", "a_uv", "a_col"};
    program_ = make_program(VS, FS, &err, attrs, 3);
    if (!program_) std::fprintf(stderr, "pk: batch shader: %s\n", err.c_str());
    u_scale_ = glGetUniformLocation(program_, "u_scale");
    u_tex_ = glGetUniformLocation(program_, "u_tex");
    glGenVertexArrays(1, &vao_);
    glGenBuffers(1, &vbo_);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)0);
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, sizeof(V), (void*)(2 * sizeof(float)));
    glEnableVertexAttribArray(2);
    glVertexAttribPointer(2, 4, GL_UNSIGNED_BYTE, GL_TRUE, sizeof(V), (void*)(4 * sizeof(float)));
    glBindVertexArray(0);
    uint8_t white[4] = {255, 255, 255, 255};
    glGenTextures(1, &white_);
    glBindTexture(GL_TEXTURE_2D, white_);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA8, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, white);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
    tex_ = white_;
    verts_.reserve(1 << 16);
}

Batch::~Batch() {
    if (!glDeleteBuffers) return;
    glDeleteBuffers(1, &vbo_);
    glDeleteVertexArrays(1, &vao_);
    glDeleteTextures(1, &white_);
    glDeleteProgram(program_);
}

void Batch::begin(int width, int height) {
    flush();
    w_ = std::max(1, width);
    h_ = std::max(1, height);
    draw_calls_ = triangles_ = 0;
    m_ = Affine();
    stack_.clear();
}

void Batch::use_texture(unsigned id, bool premultiplied) {
    if (id == 0) id = white_;
    if (id != tex_ || premultiplied != premul_) {
        flush();
        tex_ = id;
        premul_ = premultiplied;
    }
}

void Batch::flush() {
    if (verts_.empty()) return;
    glUseProgram(program_);
    glUniform4f(u_scale_, 2.0f / w_, -2.0f / h_, -1.0f, 1.0f);
    glUniform1i(u_tex_, 0);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex_);
    glEnable(GL_BLEND);
    // straight-alpha colours; the destination alpha builds up correctly for layers
    if (premul_)
        glBlendFuncSeparate(GL_ONE, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    else
        glBlendFuncSeparate(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glBindVertexArray(vao_);
    glBindBuffer(GL_ARRAY_BUFFER, vbo_);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(verts_.size() * sizeof(V)), verts_.data(), GL_STREAM_DRAW);
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)verts_.size());
    glBindVertexArray(0);
    draw_calls_++;
    triangles_ += (int)verts_.size() / 3;
    verts_.clear();
}

void Batch::vertex(Vec2 p, Vec2 uv, Color c) {
    Vec2 q = m_.apply(p);
    verts_.push_back({q.x, q.y, uv.x, uv.y, c.r, c.g, c.b, c.a});
}

// ---- solid shapes

void Batch::fill_triangle(Vec2 a, Vec2 b, Vec2 c, Color col) {
    use_texture(0);
    Vec2 uv(0.5f, 0.5f);
    vertex(a, uv, col);
    vertex(b, uv, col);
    vertex(c, uv, col);
}

void Batch::fill_poly(const Vec2* pts, int n, Color c) {
    if (n < 3) return;
    use_texture(0);
    Vec2 uv(0.5f, 0.5f);
    for (int i = 1; i + 1 < n; i++) {
        vertex(pts[0], uv, c);
        vertex(pts[i], uv, c);
        vertex(pts[i + 1], uv, c);
    }
}

void Batch::fill_quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col) {
    Vec2 p[4] = {a, b, c, d};
    fill_poly(p, 4, col);
}

void Batch::fill_rect(float x, float y, float w, float h, Color c) {
    fill_quad({x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}, c);
}

void Batch::fill_rect_gradient(float x, float y, float w, float h, Color top, Color bottom) {
    use_texture(0);
    Vec2 uv(0.5f, 0.5f);
    vertex({x, y}, uv, top);
    vertex({x + w, y}, uv, top);
    vertex({x + w, y + h}, uv, bottom);
    vertex({x, y}, uv, top);
    vertex({x + w, y + h}, uv, bottom);
    vertex({x, y + h}, uv, bottom);
}

static int arc_segments(float r) {
    return std::max(4, std::min(48, (int)std::ceil(std::sqrt(std::max(r, 1.0f)) * 2.5f)));
}

static std::vector<Vec2> round_rect_points(float x, float y, float w, float h, float r) {
    r = std::max(0.0f, std::min(r, std::min(w, h) / 2));
    std::vector<Vec2> pts;
    int seg = arc_segments(r);
    const float cx[4] = {x + w - r, x + w - r, x + r, x + r};
    const float cy[4] = {y + r, y + h - r, y + h - r, y + r};
    const float start[4] = {-90, 0, 90, 180};
    for (int k = 0; k < 4; k++)
        for (int i = 0; i <= seg; i++) {
            double a = (start[k] + 90.0 * i / seg) * PI / 180.0;
            pts.push_back({cx[k] + r * (float)std::cos(a), cy[k] + r * (float)std::sin(a)});
        }
    return pts;
}

void Batch::fill_round_rect(float x, float y, float w, float h, float r, Color c) {
    if (r <= 0.5f) { fill_rect(x, y, w, h, c); return; }
    auto pts = round_rect_points(x, y, w, h, r);
    fill_poly(pts.data(), (int)pts.size(), c);
}

void Batch::fill_circle(Vec2 o, float r, Color c) {
    int n = std::max(12, std::min(128, (int)(r * 0.8f)));
    use_texture(0);
    Vec2 uv(0.5f, 0.5f), prev(o.x + r, o.y);
    for (int i = 1; i <= n; i++) {
        double a = 2 * PI * i / n;
        Vec2 p(o.x + r * (float)std::cos(a), o.y + r * (float)std::sin(a));
        vertex(o, uv, c);
        vertex(prev, uv, c);
        vertex(p, uv, c);
        prev = p;
    }
}

// ---- outlines

void Batch::line(Vec2 a, Vec2 b, float width, Color c, bool round_caps) {
    Vec2 d = b - a;
    float len = d.length();
    if (len < 1e-6f) {
        if (round_caps) fill_circle(a, width / 2, c);
        return;
    }
    Vec2 n(-d.y / len * width / 2, d.x / len * width / 2);
    fill_quad(a + n, b + n, b - n, a - n, c);
    if (round_caps) {
        fill_circle(a, width / 2, c);
        fill_circle(b, width / 2, c);
    }
}

void Batch::stroke_poly(const Vec2* pts, int n, float width, Color c, bool closed) {
    if (n < 2) return;
    float hw = width / 2;
    // offset points on each side of every vertex: mitred, clamped so sharp corners don't spike
    std::vector<Vec2> L(n), R(n);
    for (int i = 0; i < n; i++) {
        bool has_prev = closed || i > 0, has_next = closed || i < n - 1;
        Vec2 p = pts[i];
        Vec2 d0 = has_prev ? p - pts[(i - 1 + n) % n] : pts[(i + 1) % n] - p;
        Vec2 d1 = has_next ? pts[(i + 1) % n] - p : d0;
        float l0 = std::max(d0.length(), 1e-6f), l1 = std::max(d1.length(), 1e-6f);
        Vec2 n0(-d0.y / l0, d0.x / l0), n1(-d1.y / l1, d1.x / l1);
        Vec2 m = n0 + n1;
        float ml = m.length();
        Vec2 off = n1 * hw;
        if (ml > 1e-6f) {
            m = m * (1.0f / ml);
            float k = hw / std::max(m.dot(n1), 0.25f);   // mitre, limited to 4x the half width
            off = m * k;
        }
        L[i] = p + off;
        R[i] = p - off;
    }
    int segs = closed ? n : n - 1;
    for (int i = 0; i < segs; i++) {
        int j = (i + 1) % n;
        fill_quad(L[i], L[j], R[j], R[i], c);
    }
}

void Batch::stroke_rect(float x, float y, float w, float h, float width, Color c) {
    Vec2 p[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    stroke_poly(p, 4, width, c, true);
}

void Batch::stroke_round_rect(float x, float y, float w, float h, float r, float width, Color c) {
    auto pts = round_rect_points(x, y, w, h, r);
    stroke_poly(pts.data(), (int)pts.size(), width, c, true);
}

void Batch::stroke_circle(Vec2 o, float r, float width, Color c) {
    int n = std::max(16, std::min(128, (int)(r * 0.8f)));
    std::vector<Vec2> pts(n);
    for (int i = 0; i < n; i++) {
        double a = 2 * PI * i / n;
        pts[i] = {o.x + r * (float)std::cos(a), o.y + r * (float)std::sin(a)};
    }
    stroke_poly(pts.data(), n, width, c, true);
}

void Batch::dashed_line(Vec2 a, Vec2 b, float width, float on, float off, Color c) {
    Vec2 d = b - a;
    float len = d.length();
    if (len < 1e-6f || on <= 0) return;
    Vec2 u = d * (1.0f / len);
    for (float t = 0; t < len; t += on + off)
        line(a + u * t, a + u * std::min(t + on, len), width, c);
}

// ---- pictures

void Batch::textured_quad(const Texture& t, const Vec2 pos[4], const Vec2 uv[4], Color tint) {
    if (!t.id) return;
    use_texture(t.id, t.premultiplied);
    if (t.premultiplied) {   // a tint on a premultiplied picture has to be premultiplied too
        float k = tint.a / 255.0f;
        tint = Color((uint8_t)(tint.r * k), (uint8_t)(tint.g * k), (uint8_t)(tint.b * k), tint.a);
    }
    vertex(pos[0], uv[0], tint);
    vertex(pos[1], uv[1], tint);
    vertex(pos[2], uv[2], tint);
    vertex(pos[0], uv[0], tint);
    vertex(pos[2], uv[2], tint);
    vertex(pos[3], uv[3], tint);
}

void Batch::image(const Texture& t, float sx, float sy, float sw, float sh, float x, float y, float w, float h,
                  Color tint) {
    if (!t.id) return;
    float u0 = sx / t.w, u1 = (sx + sw) / t.w, v0 = sy / t.h, v1 = (sy + sh) / t.h;
    if (t.flip_y) { v0 = 1 - v0; v1 = 1 - v1; }
    Vec2 pos[4] = {{x, y}, {x + w, y}, {x + w, y + h}, {x, y + h}};
    Vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
    textured_quad(t, pos, uv, tint);
}

void Batch::image(const Texture& t, float x, float y, float w, float h, Color tint) {
    image(t, 0, 0, (float)t.w, (float)t.h, x, y, w, h, tint);
}

}  // namespace pk
