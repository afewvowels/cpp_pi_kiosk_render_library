// pk/batch.h - batched 2D drawing in pixel coordinates (0,0 top left, y down), like a canvas:
// polygons, lines, rectangles, rounded plaques, circles and textured sprites, all collected into
// one vertex buffer and drawn with as few GL calls as possible (one per texture change).
//
// Everything goes through the current transform (set_transform / push / pop), so drawing in
// perspective by hand works the way the soccer page draws its shirt numbers.
#pragma once

#include <cstdint>
#include <string>
#include <vector>

#include "math.h"

namespace pk {

// A GL texture. Owns it: moving is fine, copying isn't.
struct Texture {
    unsigned id = 0;
    int w = 0, h = 0;
    bool flip_y = false;          // a layer's picture is stored bottom-up
    bool premultiplied = false;   // a layer's colours are already multiplied by their alpha
    Texture() = default;
    Texture(const Texture&) = delete;
    Texture& operator=(const Texture&) = delete;
    Texture(Texture&& o) noexcept { *this = static_cast<Texture&&>(o); }
    Texture& operator=(Texture&& o) noexcept;
    ~Texture();
    // RGBA8 pixels, w * h * 4 bytes, top row first. nearest = blocky pixel-art scaling; mipmaps =
    // smaller copies too, so the picture stays smooth when drawn much smaller (text in perspective).
    static Texture from_rgba(const uint8_t* rgba, int w, int h, bool nearest = false, bool mipmaps = false);
    static Texture from_png(const std::string& path, bool nearest = false);   // empty (id 0) if it fails
};

class Batch {
public:
    Batch();
    ~Batch();

    // The pixel size of what's being drawn into (the screen, the internal canvas or a layer).
    void begin(int width, int height);
    void flush();   // draws whatever is collected (called for you whenever needed)
    // Switch the pixel size being drawn into without starting over (layers use this).
    void set_target(int width, int height) { flush(); w_ = width; h_ = height; }
    int target_width() const { return w_; }
    int target_height() const { return h_; }

    // ---- solid shapes
    void fill_poly(const Vec2* pts, int n, Color c);   // convex (or a fan from pts[0])
    void fill_triangle(Vec2 a, Vec2 b, Vec2 c, Color col);
    void fill_quad(Vec2 a, Vec2 b, Vec2 c, Vec2 d, Color col);
    void fill_rect(float x, float y, float w, float h, Color c);
    void fill_round_rect(float x, float y, float w, float h, float r, Color c);
    void fill_circle(Vec2 center, float r, Color c);
    // A vertical gradient over a rectangle (top colour to bottom colour).
    void fill_rect_gradient(float x, float y, float w, float h, Color top, Color bottom);

    // ---- outlines (width in pixels; joins are mitred up to a limit, then bevelled)
    void line(Vec2 a, Vec2 b, float width, Color c, bool round_caps = false);
    void stroke_poly(const Vec2* pts, int n, float width, Color c, bool closed = true);
    void stroke_rect(float x, float y, float w, float h, float width, Color c);
    void stroke_round_rect(float x, float y, float w, float h, float r, float width, Color c);
    void stroke_circle(Vec2 center, float r, float width, Color c);
    // dashes of `on` pixels with `off` gaps along a line
    void dashed_line(Vec2 a, Vec2 b, float width, float on, float off, Color c);

    // ---- pictures
    // the whole texture into dst (x, y, w, h)
    void image(const Texture& t, float x, float y, float w, float h, Color tint = Color());
    // part of a texture (src in texture pixels) into dst
    void image(const Texture& t, float sx, float sy, float sw, float sh, float x, float y, float w, float h,
               Color tint = Color());
    // a textured quad with its own corners and texture coordinates (0..1), for anything else
    void textured_quad(const Texture& t, const Vec2 pos[4], const Vec2 uv[4], Color tint = Color());

    // ---- transform (applies to everything drawn after it)
    void set_transform(const Affine& m) { m_ = m; }
    const Affine& transform() const { return m_; }
    void push() { stack_.push_back(m_); }
    void pop() { if (!stack_.empty()) { m_ = stack_.back(); stack_.pop_back(); } }

    // ---- what it cost (counts since begin)
    int draw_calls() const { return draw_calls_; }
    int triangles() const { return triangles_; }

    // Low level: one vertex. Collects in triangles of three.
    void vertex(Vec2 p, Vec2 uv, Color c);
    // 0 = the plain white texture (solid shapes). premultiplied: blend for a layer's picture.
    void use_texture(unsigned id, bool premultiplied = false);

private:
    struct V { float x, y, u, v; uint8_t r, g, b, a; };
    std::vector<V> verts_;
    std::vector<Affine> stack_;
    Affine m_;
    unsigned program_ = 0, vao_ = 0, vbo_ = 0, white_ = 0, tex_ = 0;
    int u_scale_ = -1, u_tex_ = -1;
    bool premul_ = false;
    int w_ = 1, h_ = 1, draw_calls_ = 0, triangles_ = 0;
};

}  // namespace pk
