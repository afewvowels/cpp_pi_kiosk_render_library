// pk/math.h - small value types: 2D/3D vectors, colours and 2D affine transforms.
#pragma once

#include <cmath>
#include <cstdint>
#include <string>

namespace pk {

struct Vec2 {
    float x = 0, y = 0;
    Vec2() = default;
    Vec2(float x_, float y_) : x(x_), y(y_) {}
    Vec2 operator+(Vec2 o) const { return {x + o.x, y + o.y}; }
    Vec2 operator-(Vec2 o) const { return {x - o.x, y - o.y}; }
    Vec2 operator*(float s) const { return {x * s, y * s}; }
    float dot(Vec2 o) const { return x * o.x + y * o.y; }
    float length() const { return std::sqrt(x * x + y * y); }
};

struct Vec3 {
    double x = 0, y = 0, z = 0;
    Vec3() = default;
    Vec3(double x_, double y_, double z_) : x(x_), y(y_), z(z_) {}
    Vec3 operator+(const Vec3& o) const { return {x + o.x, y + o.y, z + o.z}; }
    Vec3 operator-(const Vec3& o) const { return {x - o.x, y - o.y, z - o.z}; }
    Vec3 operator*(double s) const { return {x * s, y * s, z * s}; }
    double dot(const Vec3& o) const { return x * o.x + y * o.y + z * o.z; }
    Vec3 cross(const Vec3& o) const { return {y * o.z - z * o.y, z * o.x - x * o.z, x * o.y - y * o.x}; }
    double length() const { return std::sqrt(dot(*this)); }
    Vec3 normalized() const { double l = length(); return l > 0 ? *this * (1.0 / l) : *this; }
};

// 8-bit RGBA, straight (not premultiplied) alpha.
struct Color {
    uint8_t r = 255, g = 255, b = 255, a = 255;
    constexpr Color() = default;
    constexpr Color(uint8_t r_, uint8_t g_, uint8_t b_, uint8_t a_ = 255) : r(r_), g(g_), b(b_), a(a_) {}
    // "#2973f2", "#2973f2cc" or "2973f2"; anything unreadable is magenta, so it shows up.
    static Color hex(const std::string& s);
    // rgba with a 0..1 alpha, like CSS rgba(253, 252, 249, 0.92)
    static Color rgba(int r, int g, int b, double a) { return Color(r, g, b, (uint8_t)std::lround(a * 255)); }
    Color with_alpha(double a01) const { return Color(r, g, b, (uint8_t)std::lround(a01 * a)); }
    // multiply rgb by k (0..1 darkens, >1 lightens), like the soccer page's shade()
    Color shade(double k) const;
    Color mix(Color o, double t) const;
};

// x' = a*x + c*y + e,  y' = b*x + d*y + f  (the canvas setTransform(a, b, c, d, e, f) convention)
struct Affine {
    float a = 1, b = 0, c = 0, d = 1, e = 0, f = 0;
    Vec2 apply(Vec2 p) const { return {a * p.x + c * p.y + e, b * p.x + d * p.y + f}; }
    Affine then(const Affine& o) const;  // this, then o
    static Affine translate(float x, float y) { return {1, 0, 0, 1, x, y}; }
    static Affine scale(float sx, float sy) { return {sx, 0, 0, sy, 0, 0}; }
    static Affine rotate(float radians);
    bool identity() const { return a == 1 && b == 0 && c == 0 && d == 1 && e == 0 && f == 0; }
};

constexpr double PI = 3.14159265358979323846;

inline double clamp(double v, double lo, double hi) { return v < lo ? lo : (v > hi ? hi : v); }

}  // namespace pk
