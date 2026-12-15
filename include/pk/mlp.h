// pk/mlp.h - run a trained network (a stack of dense layers) on the CPU, fast on a Pi's NEON.
//
// For the AI exhibits: soccer's brain is 432 -> 512 -> 512 (swish) -> 21 logits. Weights come from
// a small binary file written by tools/export_mlp.py (from a torch .pt or numpy arrays):
//
//     pk::Mlp brain;
//     if (!brain.load("brain.pkmlp")) { puts(brain.error().c_str()); }
//     brain.forward(obs.data(), 10, logits.data());   // 10 players at once, one pass over the weights
//
// File format (little endian): "PKMLP1\0\0", uint32 layer count, then per layer: uint32 inputs,
// uint32 outputs, uint32 activation (0 none, 1 swish/SiLU, 2 relu, 3 tanh), float32 weights
// (outputs x inputs, row by row), float32 biases (outputs).
#pragma once

#include <cstdint>
#include <string>
#include <vector>

namespace pk {

enum class Act : uint32_t { None = 0, Swish = 1, Relu = 2, Tanh = 3 };

struct Dense {
    int in = 0, out = 0;
    Act act = Act::None;
    std::vector<float> w;   // out x in, row by row
    std::vector<float> b;   // out
};

class Mlp {
public:
    bool load(const std::string& path);
    bool save(const std::string& path) const;
    void add(Dense layer) { layers_.push_back(std::move(layer)); }
    int inputs() const { return layers_.empty() ? 0 : layers_.front().in; }
    int outputs() const { return layers_.empty() ? 0 : layers_.back().out; }
    const std::vector<Dense>& layers() const { return layers_; }
    const std::string& error() const { return error_; }

    // x: n rows of inputs(), y: n rows of outputs(). Rows are processed together, so the weights
    // are read once per call however many rows there are.
    void forward(const float* x, int n, float* y);

private:
    std::vector<Dense> layers_;
    std::vector<float> a_, b_;   // scratch
    std::string error_;
};

// The dot product the forward pass is built on (NEON on ARM, plain C++ elsewhere). Exposed for tests.
float dot(const float* a, const float* b, int n);

// Softmax over n logits, in place; returns the index of the largest.
int softmax(float* z, int n);

}  // namespace pk
