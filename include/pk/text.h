// pk/text.h - TrueType text, baked into a texture once per size (stb_truetype).
//
//     Font& f = app.font(true);                       // DejaVu Sans Bold, shipped with the library
//     f.draw(batch, "Cube Cup", 40, x, y, Color::hex("#2a2825"), Align::Center);
//     float w = f.measure("2:18", 24);
//
// Text is UTF-8. Each size is rasterized the first time it's used (Latin-1 plus a few typographic
// marks: – — · ’ “ ” … ✓); letter_spacing adds pixels between letters like CSS letter-spacing.
#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include "batch.h"

namespace pk {

enum class Align { Left, Center, Right };
enum class Baseline { Top, Middle, Alphabetic, Bottom };

class Font {
public:
    // mipmaps: for text drawn much smaller than it was baked (through a transform, in perspective):
    // bake it big (draw at, say, 96 px) and let the GPU shrink it smoothly. padding: pixels between
    // letters in the atlas (more keeps shrunken letters from picking up their neighbours' edges).
    explicit Font(const std::string& ttf_path, bool mipmaps = false, int padding = 1);
    ~Font();
    bool ok() const { return !data_.empty(); }

    float measure(const std::string& text, float px, float letter_spacing = 0);
    void draw(Batch& b, const std::string& text, float px, float x, float y, Color c,
              Align align = Align::Left, Baseline base = Baseline::Middle, float letter_spacing = 0);
    // line height and ascent at this size, in pixels
    float ascent(float px);
    float descent(float px);

private:
    struct Size;
    Size& size(float px);
    std::vector<unsigned char> data_;
    bool mipmaps_ = false;
    int padding_ = 1;
    std::map<int, std::unique_ptr<Size>> sizes_;
    void* info_ = nullptr;
};

// UTF-8 to code points (bad bytes become U+FFFD)
std::vector<int> utf8_decode(const std::string& s);

}  // namespace pk
