#include "pk/layer.h"

#include <algorithm>
#include <cstdio>

#include "pk/gl.h"

namespace pk {

Layer::~Layer() { release(); }

void Layer::release() {
    if (!glDeleteFramebuffers) return;
    if (fbo_) glDeleteFramebuffers(1, &fbo_);
    if (ms_fbo_) glDeleteFramebuffers(1, &ms_fbo_);
    if (ms_rb_) glDeleteRenderbuffers(1, &ms_rb_);
    fbo_ = ms_fbo_ = ms_rb_ = 0;
    tex_ = Texture();
}

void Layer::resize(int w, int h, int msaa) {
    if (w == w_ && h == h_ && msaa == msaa_ && fbo_) return;
    release();
    w_ = std::max(1, w);
    h_ = std::max(1, h);
    msaa_ = msaa;
    invalidate();
    tex_ = Texture::from_rgba(nullptr, w_, h_);
    tex_.flip_y = true;          // GL keeps pictures bottom row first
    tex_.premultiplied = true;   // see Batch::flush: colours blend into transparent black
    glGenFramebuffers(1, &fbo_);
    glBindFramebuffer(GL_FRAMEBUFFER, fbo_);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, tex_.id, 0);
    if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE)
        std::fprintf(stderr, "pk: layer %dx%d isn't complete\n", w_, h_);
    if (msaa_ > 0) {   // draw into a multisampled buffer, then resolve into the texture in end()
        GLint max_samples = 0;
        glGetIntegerv(GL_MAX_SAMPLES, &max_samples);
        int samples = std::min(msaa_, (int)max_samples);
        if (samples > 1) {
            glGenRenderbuffers(1, &ms_rb_);
            glBindRenderbuffer(GL_RENDERBUFFER, ms_rb_);
            glRenderbufferStorageMultisample(GL_RENDERBUFFER, samples, GL_RGBA8, w_, h_);
            glGenFramebuffers(1, &ms_fbo_);
            glBindFramebuffer(GL_FRAMEBUFFER, ms_fbo_);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_RENDERBUFFER, ms_rb_);
            if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) {
                std::fprintf(stderr, "pk: %dx multisampling isn't available for layers; drawing without it\n", samples);
                glDeleteFramebuffers(1, &ms_fbo_);
                glDeleteRenderbuffers(1, &ms_rb_);
                ms_fbo_ = ms_rb_ = 0;
            }
        }
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
}

void Layer::begin(Batch& b, Color clear) {
    b.flush();
    glGetIntegerv(GL_FRAMEBUFFER_BINDING, &prev_fbo_);
    glGetIntegerv(GL_VIEWPORT, prev_vp_);
    prev_w_ = b.target_width();
    prev_h_ = b.target_height();
    glBindFramebuffer(GL_FRAMEBUFFER, ms_fbo_ ? ms_fbo_ : fbo_);
    glViewport(0, 0, w_, h_);
    glClearColor(clear.r / 255.0f, clear.g / 255.0f, clear.b / 255.0f, clear.a / 255.0f);
    glClear(GL_COLOR_BUFFER_BIT);
    b.set_target(w_, h_);
    b.push();
    b.set_transform(Affine());
}

void Layer::end(Batch& b) {
    b.flush();
    b.pop();
    if (ms_fbo_) {
        glBindFramebuffer(GL_READ_FRAMEBUFFER, ms_fbo_);
        glBindFramebuffer(GL_DRAW_FRAMEBUFFER, fbo_);
        glBlitFramebuffer(0, 0, w_, h_, 0, 0, w_, h_, GL_COLOR_BUFFER_BIT, GL_NEAREST);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, (GLuint)prev_fbo_);
    glViewport(prev_vp_[0], prev_vp_[1], prev_vp_[2], prev_vp_[3]);
    b.set_target(prev_w_, prev_h_);
    valid_ = true;
}

bool Layer::stale(const std::string& key) {
    if (valid_ && key == key_) return false;
    key_ = key;
    return true;
}

}  // namespace pk
