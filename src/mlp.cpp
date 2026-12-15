#include "pk/mlp.h"

#include <cmath>
#include <cstdio>
#include <cstring>

#if defined(__ARM_NEON) || defined(__ARM_NEON__)
#include <arm_neon.h>
#define PK_NEON 1
#endif

namespace pk {

float dot(const float* a, const float* b, int n) {
    int i = 0;
#ifdef PK_NEON
    float32x4_t s0 = vdupq_n_f32(0), s1 = s0, s2 = s0, s3 = s0;
    for (; i + 16 <= n; i += 16) {
        s0 = vmlaq_f32(s0, vld1q_f32(a + i), vld1q_f32(b + i));
        s1 = vmlaq_f32(s1, vld1q_f32(a + i + 4), vld1q_f32(b + i + 4));
        s2 = vmlaq_f32(s2, vld1q_f32(a + i + 8), vld1q_f32(b + i + 8));
        s3 = vmlaq_f32(s3, vld1q_f32(a + i + 12), vld1q_f32(b + i + 12));
    }
    float32x4_t s = vaddq_f32(vaddq_f32(s0, s1), vaddq_f32(s2, s3));
    for (; i + 4 <= n; i += 4) s = vmlaq_f32(s, vld1q_f32(a + i), vld1q_f32(b + i));
    float lanes[4];
    vst1q_f32(lanes, s);
    float total = (lanes[0] + lanes[1]) + (lanes[2] + lanes[3]);
#else
    float s0 = 0, s1 = 0, s2 = 0, s3 = 0;   // four sums: lets the compiler vectorize it
    for (; i + 4 <= n; i += 4) {
        s0 += a[i] * b[i];
        s1 += a[i + 1] * b[i + 1];
        s2 += a[i + 2] * b[i + 2];
        s3 += a[i + 3] * b[i + 3];
    }
    float total = (s0 + s1) + (s2 + s3);
#endif
    for (; i < n; i++) total += a[i] * b[i];
    return total;
}

int softmax(float* z, int n) {
    int best = 0;
    for (int i = 1; i < n; i++)
        if (z[i] > z[best]) best = i;
    float m = z[best], sum = 0;
    for (int i = 0; i < n; i++) sum += (z[i] = std::exp(z[i] - m));
    for (int i = 0; i < n; i++) z[i] /= sum;
    return best;
}

void Mlp::forward(const float* x, int n, float* y) {
    const float* in = x;
    for (size_t l = 0; l < layers_.size(); l++) {
        const Dense& L = layers_[l];
        bool last = l + 1 == layers_.size();
        std::vector<float>& buf = (l % 2 == 0) ? a_ : b_;
        float* out = last ? y : (buf.resize((size_t)n * L.out), buf.data());
        // weights row by row, every input row against each: each weight row is read once a call
        for (int j = 0; j < L.out; j++) {
            const float* w = L.w.data() + (size_t)j * L.in;
            for (int r = 0; r < n; r++) {
                float v = L.b[j] + dot(w, in + (size_t)r * L.in, L.in);
                switch (L.act) {
                    case Act::Swish: v = v / (1.0f + std::exp(-v)); break;
                    case Act::Relu: v = v > 0 ? v : 0; break;
                    case Act::Tanh: v = std::tanh(v); break;
                    case Act::None: break;
                }
                out[(size_t)r * L.out + j] = v;
            }
        }
        in = out;
    }
}

static const char MAGIC[8] = {'P', 'K', 'M', 'L', 'P', '1', 0, 0};

bool Mlp::load(const std::string& path) {
    layers_.clear();
    FILE* f = std::fopen(path.c_str(), "rb");
    if (!f) { error_ = "can't open " + path; return false; }
    char magic[8];
    uint32_t count = 0;
    bool ok = std::fread(magic, 1, 8, f) == 8 && std::memcmp(magic, MAGIC, 8) == 0 &&
              std::fread(&count, 4, 1, f) == 1 && count > 0 && count < 64;
    if (!ok) error_ = path + " isn't a pkmlp file (tools/export_mlp.py writes them)";
    for (uint32_t l = 0; ok && l < count; l++) {
        uint32_t hdr[3];
        if (std::fread(hdr, 4, 3, f) != 3 || hdr[0] == 0 || hdr[1] == 0 || hdr[0] > 1 << 20 || hdr[1] > 1 << 20 ||
            hdr[2] > 3) {
            error_ = path + ": layer " + std::to_string(l) + " has a bad header";
            ok = false;
            break;
        }
        Dense d;
        d.in = (int)hdr[0];
        d.out = (int)hdr[1];
        d.act = (Act)hdr[2];
        d.w.resize((size_t)d.in * d.out);
        d.b.resize(d.out);
        if (!layers_.empty() && layers_.back().out != d.in) {
            error_ = path + ": layer " + std::to_string(l) + " takes " + std::to_string(d.in) + " inputs but the one before gives " +
                     std::to_string(layers_.back().out);
            ok = false;
            break;
        }
        if (std::fread(d.w.data(), 4, d.w.size(), f) != d.w.size() || std::fread(d.b.data(), 4, d.b.size(), f) != d.b.size()) {
            error_ = path + ": the file ends early (layer " + std::to_string(l) + ")";
            ok = false;
            break;
        }
        layers_.push_back(std::move(d));
    }
    std::fclose(f);
    if (!ok) layers_.clear();
    return ok;
}

bool Mlp::save(const std::string& path) const {
    FILE* f = std::fopen(path.c_str(), "wb");
    if (!f) return false;
    uint32_t count = (uint32_t)layers_.size();
    std::fwrite(MAGIC, 1, 8, f);
    std::fwrite(&count, 4, 1, f);
    for (const Dense& d : layers_) {
        uint32_t hdr[3] = {(uint32_t)d.in, (uint32_t)d.out, (uint32_t)d.act};
        std::fwrite(hdr, 4, 3, f);
        std::fwrite(d.w.data(), 4, d.w.size(), f);
        std::fwrite(d.b.data(), 4, d.b.size(), f);
    }
    return std::fclose(f) == 0;
}

}  // namespace pk
