// pk/layer.h - an offscreen picture you draw into once and reuse every frame.
//
// The trick that made the soccer page fast on a Pi: the pitch, lines and walls only change when the
// camera moves, so draw them into a Layer when they change and copy the Layer in every frame (one
// textured rectangle instead of a hundred shapes). Layers can also be the internal resolution:
// draw everything at 1280 wide into one and stretch it onto a 4K screen.
//
//     bg.draw_cached(batch, camera.key(), [&] { draw_pitch(); });   // the usual way (see below)
// or by hand:
//     if (bg.stale(key_for(camera))) { bg.begin(batch); draw_pitch(); bg.end(batch); }
//     batch.image(bg.texture(), 0, 0, w, h);
#pragma once

#include <string>

#include "batch.h"

namespace pk {

class Layer {
public:
    Layer() = default;
    Layer(int w, int h, int msaa = 0) { resize(w, h, msaa); }
    ~Layer();
    Layer(const Layer&) = delete;
    Layer& operator=(const Layer&) = delete;

    void resize(int w, int h, int msaa = 0);   // a no-op if already that size
    int width() const { return w_; }
    int height() const { return h_; }

    // Draw into the layer between begin and end (it starts cleared to `clear`, transparent by default).
    void begin(Batch& b, Color clear = Color(0, 0, 0, 0));
    void end(Batch& b);
    const Texture& texture() const { return tex_; }

    // Keeping a layer up to date: true (and remembers `key`) when key differs from the one it was
    // last drawn for, so you know to redraw it. invalidate() forces the next stale() to say true.
    bool stale(const std::string& key);
    void invalidate() { key_.clear(); valid_ = false; }

    // The usual way to use a layer for something that only sometimes changes (a pitch that only
    // moves with the camera): while `key` keeps changing, `draw` goes straight into the current
    // target (switching targets every frame costs a tile-based GPU like the Pi's more than it
    // saves); once the key has held still for `settle` frames, `draw` runs once into the layer
    // and the layer is copied in from then on. The layer should be the size of the target.
    template <class F>
    void draw_cached(Batch& b, const std::string& key, F&& draw, int settle = 2) {
        same_ = key == seen_ ? same_ + 1 : 0;
        seen_ = key;
        if (same_ < settle) {
            draw();
            return;
        }
        if (stale(key)) {
            begin(b);
            draw();
            end(b);
        }
        b.image(tex_, 0, 0, (float)w_, (float)h_);
    }

private:
    void release();
    Texture tex_;
    unsigned fbo_ = 0, ms_fbo_ = 0, ms_rb_ = 0;
    int w_ = 0, h_ = 0, msaa_ = 0, prev_fbo_ = 0, prev_vp_[4] = {0, 0, 0, 0}, prev_w_ = 1, prev_h_ = 1;
    std::string key_, seen_;
    int same_ = 0;
    bool valid_ = false;
};

}  // namespace pk
