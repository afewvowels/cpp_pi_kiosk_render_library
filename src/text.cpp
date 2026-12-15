#include "pk/text.h"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <fstream>
#include <iterator>

#include "pk/gl.h"
#include "stb_truetype.h"

namespace pk {

std::vector<int> utf8_decode(const std::string& s) {
    std::vector<int> out;
    for (size_t i = 0; i < s.size();) {
        unsigned char c = (unsigned char)s[i];
        int cp, n;
        if (c < 0x80) { cp = c; n = 1; }
        else if ((c >> 5) == 6) { cp = c & 0x1f; n = 2; }
        else if ((c >> 4) == 14) { cp = c & 0x0f; n = 3; }
        else if ((c >> 3) == 30) { cp = c & 0x07; n = 4; }
        else { out.push_back(0xfffd); i++; continue; }
        if (i + n > s.size()) { out.push_back(0xfffd); break; }
        bool bad = false;
        for (int k = 1; k < n; k++) {
            unsigned char d = (unsigned char)s[i + k];
            if ((d >> 6) != 2) { bad = true; break; }
            cp = (cp << 6) | (d & 0x3f);
        }
        out.push_back(bad ? 0xfffd : cp);
        i += bad ? 1 : n;
    }
    return out;
}

// The characters every size is baked with: printable ASCII and Latin-1, plus typographic marks.
static const int EXTRA[] = {0x2013, 0x2014, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2026, 0x2032,
                            0x2190, 0x2192, 0x2212, 0x2713, 0x00b7, 0xfffd};

struct Font::Size {
    Texture tex;
    std::vector<stbtt_packedchar> ascii;   // 32..255
    std::vector<stbtt_packedchar> extra;   // EXTRA[]
    float scale = 1, ascent = 0, descent = 0;
    const stbtt_packedchar* glyph(int cp) const {
        if (cp >= 32 && cp <= 255) return &ascii[cp - 32];
        for (size_t i = 0; i < std::size(EXTRA); i++)
            if (EXTRA[i] == cp) return &extra[i];
        return &extra[std::size(EXTRA) - 1];   // U+FFFD
    }
};

Font::Font(const std::string& path, bool mipmaps, int padding) : mipmaps_(mipmaps), padding_(std::max(1, padding)) {
    std::ifstream f(path, std::ios::binary);
    if (!f) {
        std::fprintf(stderr, "pk: can't open font %s\n", path.c_str());
        return;
    }
    data_.assign(std::istreambuf_iterator<char>(f), std::istreambuf_iterator<char>());
    auto* info = new stbtt_fontinfo;
    if (!stbtt_InitFont(info, data_.data(), stbtt_GetFontOffsetForIndex(data_.data(), 0))) {
        std::fprintf(stderr, "pk: %s isn't a font stb_truetype can read\n", path.c_str());
        delete info;
        data_.clear();
        return;
    }
    info_ = info;
}

Font::~Font() { delete static_cast<stbtt_fontinfo*>(info_); }

Font::Size& Font::size(float px) {
    int key = (int)std::lround(px * 4);   // quarter-pixel steps share an atlas
    auto it = sizes_.find(key);
    if (it != sizes_.end()) return *it->second;
    auto s = std::make_unique<Size>();
    float real = key / 4.0f;
    auto* info = static_cast<stbtt_fontinfo*>(info_);
    s->scale = stbtt_ScaleForPixelHeight(info, real);
    int a, d, g;
    stbtt_GetFontVMetrics(info, &a, &d, &g);
    s->ascent = a * s->scale;
    s->descent = -d * s->scale;
    // atlas big enough for ~240 glyphs at this size (with 2x horizontal oversampling)
    int side = 128;
    float cell = real + 2.0f * padding_;
    while ((float)side * side < cell * cell * 2.2f * 260) side *= 2;
    std::vector<unsigned char> alpha((size_t)side * side);
    s->ascii.resize(224);
    s->extra.resize(std::size(EXTRA));
    for (int attempt = 0; attempt < 3; attempt++) {
        stbtt_pack_context pc;
        stbtt_PackBegin(&pc, alpha.data(), side, side, 0, padding_, nullptr);
        stbtt_PackSetOversampling(&pc, real < 40 ? 2 : 1, 1);
        stbtt_pack_range ranges[2] = {};
        ranges[0].font_size = real;
        ranges[0].first_unicode_codepoint_in_range = 32;
        ranges[0].num_chars = 224;
        ranges[0].chardata_for_range = s->ascii.data();
        ranges[1].font_size = real;
        ranges[1].array_of_unicode_codepoints = const_cast<int*>(EXTRA);
        ranges[1].num_chars = (int)std::size(EXTRA);
        ranges[1].chardata_for_range = s->extra.data();
        int ok = stbtt_PackFontRanges(&pc, data_.data(), 0, ranges, 2);
        stbtt_PackEnd(&pc);
        if (ok) break;
        side *= 2;   // didn't fit: a bigger atlas
        alpha.assign((size_t)side * side, 0);
    }
    std::vector<uint8_t> rgba((size_t)side * side * 4);
    for (size_t i = 0; i < alpha.size(); i++) {
        rgba[i * 4 + 0] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
        rgba[i * 4 + 3] = alpha[i];
    }
    s->tex = Texture::from_rgba(rgba.data(), side, side, false, mipmaps_);
    auto& ref = *s;
    sizes_[key] = std::move(s);
    return ref;
}

float Font::ascent(float px) { return ok() ? size(px).ascent : px * 0.8f; }
float Font::descent(float px) { return ok() ? size(px).descent : px * 0.2f; }

float Font::measure(const std::string& text, float px, float spacing) {
    if (!ok()) return 0;
    Size& s = size(px);
    auto* info = static_cast<stbtt_fontinfo*>(info_);
    auto cps = utf8_decode(text);
    float w = 0;
    for (size_t i = 0; i < cps.size(); i++) {
        w += s.glyph(cps[i])->xadvance;
        if (i + 1 < cps.size()) w += stbtt_GetCodepointKernAdvance(info, cps[i], cps[i + 1]) * s.scale + spacing;
    }
    return w;
}

void Font::draw(Batch& b, const std::string& text, float px, float x, float y, Color c, Align align, Baseline base,
                float spacing) {
    if (!ok() || text.empty()) return;
    Size& s = size(px);
    auto* info = static_cast<stbtt_fontinfo*>(info_);
    if (align != Align::Left) {
        float w = measure(text, px, spacing);
        x -= align == Align::Center ? w / 2 : w;
    }
    switch (base) {   // y -> the alphabetic baseline
        case Baseline::Top: y += s.ascent; break;
        case Baseline::Middle: y += (s.ascent - s.descent) / 2; break;
        case Baseline::Bottom: y -= s.descent; break;
        case Baseline::Alphabetic: break;
    }
    auto cps = utf8_decode(text);
    float pen = x;
    for (size_t i = 0; i < cps.size(); i++) {
        const stbtt_packedchar* g = s.glyph(cps[i]);
        float qx0 = pen + g->xoff, qy0 = y + g->yoff, qx1 = pen + g->xoff2, qy1 = y + g->yoff2;
        if (g->x1 > g->x0) {
            float u0 = g->x0 / (float)s.tex.w, v0 = g->y0 / (float)s.tex.h;
            float u1 = g->x1 / (float)s.tex.w, v1 = g->y1 / (float)s.tex.h;
            Vec2 pos[4] = {{qx0, qy0}, {qx1, qy0}, {qx1, qy1}, {qx0, qy1}};
            Vec2 uv[4] = {{u0, v0}, {u1, v0}, {u1, v1}, {u0, v1}};
            b.textured_quad(s.tex, pos, uv, c);
        }
        pen += g->xadvance;
        if (i + 1 < cps.size()) pen += stbtt_GetCodepointKernAdvance(info, cps[i], cps[i + 1]) * s.scale + spacing;
    }
}

}  // namespace pk
