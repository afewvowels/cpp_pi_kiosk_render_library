#include "pk/math.h"

#include <cctype>
#include <cstdlib>

namespace pk {

Color Color::hex(const std::string& s) {
    std::string h = s;
    if (!h.empty() && h[0] == '#') h = h.substr(1);
    if (h.size() == 3) h = std::string{h[0], h[0], h[1], h[1], h[2], h[2]};
    if (h.size() != 6 && h.size() != 8) return Color(255, 0, 255);
    for (char ch : h)
        if (!std::isxdigit(static_cast<unsigned char>(ch))) return Color(255, 0, 255);
    auto byte = [&](int i) { return (uint8_t)std::strtol(h.substr(i, 2).c_str(), nullptr, 16); };
    return Color(byte(0), byte(2), byte(4), h.size() == 8 ? byte(6) : 255);
}

Color Color::shade(double k) const {
    auto ch = [&](uint8_t v) { return (uint8_t)clamp(std::lround(v * k), 0, 255); };
    return Color(ch(r), ch(g), ch(b), a);
}

Color Color::mix(Color o, double t) const {
    auto ch = [&](uint8_t p, uint8_t q) { return (uint8_t)clamp(std::lround(p + (q - p) * t), 0, 255); };
    return Color(ch(r, o.r), ch(g, o.g), ch(b, o.b), ch(a, o.a));
}

Affine Affine::then(const Affine& o) const {
    // apply this first, then o:  o(this(p))
    return {o.a * a + o.c * b, o.b * a + o.d * b,
            o.a * c + o.c * d, o.b * c + o.d * d,
            o.a * e + o.c * f + o.e, o.b * e + o.d * f + o.f};
}

Affine Affine::rotate(float t) {
    float c = std::cos(t), s = std::sin(t);
    return {c, s, -s, c, 0, 0};
}

}  // namespace pk
