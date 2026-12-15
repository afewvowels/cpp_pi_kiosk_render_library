// pk/shader.h - a full-screen fragment shader, for procedural pictures like the Noise Gallery.
//
//     pk::Effect fx(R"( uniform float u_time; ... void main() { o_color = vec4(...); } )");
//     fx.set("u_speed", 0.3f);
//     fx.draw(app.width(), app.height(), app.time());       // fills the current target
//
// Write the body only: the library adds the #version line and precision for the context it got,
// and provides:  in vec2 v_uv (0..1, origin bottom left);  out vec4 o_color;
//                uniform vec2 u_resolution (pixels);  uniform float u_time (seconds).
#pragma once

#include <map>
#include <string>

namespace pk {

class Effect {
public:
    explicit Effect(const std::string& fragment_body);
    ~Effect();
    Effect(const Effect&) = delete;
    Effect& operator=(const Effect&) = delete;
    bool ok() const { return program_ != 0; }
    const std::string& error() const { return error_; }

    void set(const std::string& name, float v);
    void set(const std::string& name, float x, float y);
    void set(const std::string& name, float x, float y, float z);
    void set(const std::string& name, float x, float y, float z, float w);
    // Draws over the whole current target (call Batch::flush() first if you've drawn with it).
    void draw(int width, int height, double time);

private:
    int loc(const std::string& name);
    unsigned program_ = 0, vao_ = 0;
    std::map<std::string, int> locs_;
    std::string error_;
};

// Compile and link a program from vertex and fragment sources (without #version lines).
// Returns 0 and fills `error` on failure. Shared by the batch, effects and anything custom.
unsigned make_program(const std::string& vs_body, const std::string& fs_body, std::string* error,
                      const char* const* attributes = nullptr, int n_attributes = 0);

}  // namespace pk
