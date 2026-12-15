#include "pk/shader.h"

#include <algorithm>
#include <vector>

#include "pk/gl.h"

namespace pk {

static unsigned compile(GLenum type, const std::string& body, std::string* error) {
    std::string src = std::string(glsl_header()) + body;
    unsigned s = glCreateShader(type);
    const char* p = src.c_str();
    glShaderSource(s, 1, &p, nullptr);
    glCompileShader(s);
    GLint ok = 0;
    glGetShaderiv(s, GL_COMPILE_STATUS, &ok);
    if (!ok) {
        GLint n = 0;
        glGetShaderiv(s, GL_INFO_LOG_LENGTH, &n);
        std::vector<char> log(std::max(n, 1));
        glGetShaderInfoLog(s, (GLsizei)log.size(), nullptr, log.data());
        if (error) *error = std::string(type == GL_VERTEX_SHADER ? "vertex" : "fragment") + " shader: " + log.data();
        glDeleteShader(s);
        return 0;
    }
    return s;
}

unsigned make_program(const std::string& vs_body, const std::string& fs_body, std::string* error,
                      const char* const* attributes, int n_attributes) {
    unsigned vs = compile(GL_VERTEX_SHADER, vs_body, error);
    if (!vs) return 0;
    unsigned fs = compile(GL_FRAGMENT_SHADER, fs_body, error);
    if (!fs) { glDeleteShader(vs); return 0; }
    unsigned p = glCreateProgram();
    glAttachShader(p, vs);
    glAttachShader(p, fs);
    for (int i = 0; i < n_attributes; i++) glBindAttribLocation(p, (GLuint)i, attributes[i]);
    glLinkProgram(p);
    glDeleteShader(vs);
    glDeleteShader(fs);
    GLint ok = 0;
    glGetProgramiv(p, GL_LINK_STATUS, &ok);
    if (!ok) {
        GLint n = 0;
        glGetProgramiv(p, GL_INFO_LOG_LENGTH, &n);
        std::vector<char> log(std::max(n, 1));
        glGetProgramInfoLog(p, (GLsizei)log.size(), nullptr, log.data());
        if (error) *error = std::string("link: ") + log.data();
        glDeleteProgram(p);
        return 0;
    }
    return p;
}

// A single triangle that covers the screen; its uv runs 0..1 across the visible part.
static const char* EFFECT_VS = R"(
out vec2 v_uv;
void main() {
    vec2 p = vec2(float((gl_VertexID & 1) << 2) - 1.0, float((gl_VertexID & 2) << 1) - 1.0);
    v_uv = p * 0.5 + 0.5;
    gl_Position = vec4(p, 0.0, 1.0);
}
)";

Effect::Effect(const std::string& body) {
    std::string fs = "in vec2 v_uv;\nout vec4 o_color;\nuniform vec2 u_resolution;\nuniform float u_time;\n" + body;
    program_ = make_program(EFFECT_VS, fs, &error_);
    glGenVertexArrays(1, &vao_);
}

Effect::~Effect() {
    if (!glDeleteProgram) return;
    if (program_) glDeleteProgram(program_);
    glDeleteVertexArrays(1, &vao_);
}

int Effect::loc(const std::string& name) {
    auto it = locs_.find(name);
    if (it != locs_.end()) return it->second;
    int l = program_ ? glGetUniformLocation(program_, name.c_str()) : -1;
    locs_[name] = l;
    return l;
}

void Effect::set(const std::string& n, float v) { if (program_) { glUseProgram(program_); glUniform1f(loc(n), v); } }
void Effect::set(const std::string& n, float x, float y) {
    if (program_) { glUseProgram(program_); glUniform2f(loc(n), x, y); }
}
void Effect::set(const std::string& n, float x, float y, float z) {
    if (program_) { glUseProgram(program_); glUniform3f(loc(n), x, y, z); }
}
void Effect::set(const std::string& n, float x, float y, float z, float w) {
    if (program_) { glUseProgram(program_); glUniform4f(loc(n), x, y, z, w); }
}

void Effect::draw(int width, int height, double time) {
    if (!program_) return;
    glUseProgram(program_);
    glUniform2f(loc("u_resolution"), (float)width, (float)height);
    glUniform1f(loc("u_time"), (float)time);
    glDisable(GL_BLEND);
    glBindVertexArray(vao_);
    glDrawArrays(GL_TRIANGLES, 0, 3);
    glBindVertexArray(0);
}

}  // namespace pk
