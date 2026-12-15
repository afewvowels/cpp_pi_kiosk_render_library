// hello_kiosk - a tour of cpp_pi_kiosk_render_library in one small program:
//   * a full-screen shader background (the Noise Gallery's kind of drawing)
//   * a 3D pitch drawn once into a Layer and reused while the camera holds still
//   * shaded cubes, sorted far to near, moving on the fixed-step clock
//   * a museum plaque with text
//   * the stats overlay (S) and screenshots (F12)
// Keys: C turns the camera orbit on and off, S the stats, Esc quits. Settings: hello.conf.
#include <pk/pk.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>
#include <vector>

namespace {

const char* BACKGROUND = R"(
uniform float u_speed;
// soft drifting colour: value noise, two octaves
float hash(vec2 p) { return fract(sin(dot(p, vec2(127.1, 311.7))) * 43758.5453); }
float noise(vec2 p) {
    vec2 i = floor(p), f = fract(p);
    vec2 u = f * f * (3.0 - 2.0 * f);
    return mix(mix(hash(i), hash(i + vec2(1, 0)), u.x), mix(hash(i + vec2(0, 1)), hash(i + vec2(1, 1)), u.x), u.y);
}
void main() {
    vec2 p = v_uv * vec2(u_resolution.x / u_resolution.y, 1.0) * 3.0;
    float t = u_time * u_speed;
    float n = 0.65 * noise(p + vec2(t, t * 0.4)) + 0.35 * noise(p * 2.1 - vec2(t * 0.7, 0.0));
    vec3 a = vec3(0.13, 0.15, 0.21), b = vec3(0.24, 0.28, 0.40);
    o_color = vec4(mix(a, b, n) * (0.8 + 0.2 * v_uv.y), 1.0);
}
)";

struct Cube {
    double x, y, phase;
    pk::Color color;
};

class Hello : public pk::App {
    std::unique_ptr<pk::Effect> bg_;
    pk::Layer pitch_;
    pk::Camera cam_;
    std::vector<Cube> cubes_;
    double orbit_ = 0;
    bool orbiting_ = false;
    int pitch_redraws_ = 0;

public:
    void setup() override {
        bg_ = std::make_unique<pk::Effect>(BACKGROUND);
        if (!bg_->ok()) std::fprintf(stderr, "background shader: %s\n", bg_->error().c_str());
        orbiting_ = config().flag("ORBIT", false);
        const char* kit[] = {"#d2662b", "#2468d8", "#e8b625", "#8a3fd1", "#3fb6c9", "#c8283c"};
        int n = std::max(1, std::min(60, config().integer("CUBES", 10)));
        int cols = std::max(1, (int)std::ceil(std::sqrt(n * 2.5))), rows = (n + cols - 1) / cols;
        for (int i = 0; i < n; i++) {   // spread over the pitch in a grid
            double fx = cols > 1 ? (i % cols) / (cols - 1.0) : 0.5, fy = rows > 1 ? (i / cols) / (rows - 1.0) : 0.5;
            cubes_.push_back({-12.0 + 24.0 * fx, -6.0 + 12.0 * fy, i * 0.7, pk::Color::hex(kit[i % 6])});
        }
        pitch_.resize(width(), height(), layer_msaa());
    }

    void on_key(int key) override {
        if (key == 'c') orbiting_ = !orbiting_;
    }

    void on_resize(int w, int h) override { pitch_.resize(w, h, layer_msaa()); }

    void update(double dt) override {
        if (orbiting_) orbit_ += dt * 0.15;
    }

    void place_camera() {
        double r = 30, a = -PI_2 + orbit_;
        cam_.look_at({r * std::cos(a), r * std::sin(a), 16}, {0, 0, -1.5});
        cam_.set_screen(width(), height(), 45 * pk::PI / 180);
    }
    static constexpr double PI_2 = pk::PI / 2;

    void draw_pitch(pk::Batch& b) {
        const double L = 16, W = 10;
        pk::draw_ground(b, cam_, {{-L - 2, -W - 2, 0}, {L + 2, -W - 2, 0}, {L + 2, W + 2, 0}, {-L - 2, W + 2, 0}},
                        pk::Color::hex("#2d6a2f"));
        for (int i = 0; i < 8; i++) {   // mown stripes
            double x0 = -L + 2 * L * i / 8, x1 = -L + 2 * L * (i + 1) / 8;
            pk::draw_ground(b, cam_, {{x0, -W, 0}, {x1, -W, 0}, {x1, W, 0}, {x0, W, 0}},
                            pk::Color::hex(i % 2 ? "#3a7a38" : "#347235"));
        }
        pk::Color white(240, 240, 235, 220);
        float lw = std::max(1.5f, height() / 400.0f);
        pk::draw_ground(b, cam_, {{-L, -W, 0}, {L, -W, 0}, {L, W, 0}, {-L, W, 0}}, pk::Color(0, 0, 0, 0), white, lw);
        pk::draw_line3d(b, cam_, {0, -W, 0}, {0, W, 0}, lw, white);
        std::vector<pk::Vec3> circle;
        for (int i = 0; i < 48; i++) circle.push_back({3 * std::cos(i * pk::PI / 24), 3 * std::sin(i * pk::PI / 24), 0});
        pk::draw_ground(b, cam_, circle, pk::Color(0, 0, 0, 0), white, lw);
        pitch_redraws_++;
    }

    void render(double alpha) override {
        pk::Batch& b = batch();
        bg_->draw(width(), height(), time());

        // the pitch: drawn straight in while the camera moves, saved in its layer once it's still
        place_camera();
        pitch_.draw_cached(b, cam_.key(), [&] { draw_pitch(b); });

        // the cubes bob and turn on the simulation clock, far ones first
        double t = time() + alpha / sim_hz();
        std::vector<std::pair<double, pk::Box>> boxes;
        for (const Cube& c : cubes_) {
            pk::Box box;
            double hop = std::max(0.0, std::sin(t * 2.2 + c.phase)) * 0.8;
            box.center = {c.x + std::sin(t * 0.5 + c.phase) * 1.5, c.y, 0.5 + hop};
            box.yaw = t * 0.9 + c.phase;
            box.color = c.color;
            boxes.push_back({cam_.project(box.center).z, box});
        }
        std::sort(boxes.begin(), boxes.end(), [](auto& a, auto& b) { return a.first > b.first; });
        for (auto& [depth, box] : boxes) {
            pk::Vec3 s = cam_.project({box.center.x, box.center.y, 0});   // a shadow first
            float rx = (float)(cam_.focal * 0.6 / std::max(s.z, 1.0));
            b.push();
            b.set_transform(pk::Affine::scale(1, 0.45f).then(pk::Affine::translate((float)s.x, (float)s.y)));
            b.fill_circle({0, 0}, rx, pk::Color(0, 0, 0, 60));
            b.pop();
            pk::draw_box(b, cam_, box);
        }

        // a plaque, like the museum labels on keithbsmith.com
        pk::Font& bold = font(true);
        pk::Font& reg = font();
        float fs = height() * 0.034f, sub = fs * 0.5f;
        std::string title = "cpp_pi_kiosk_render_library", line = "hello_kiosk  ·  ";
        int secs = (int)time();
        char clock[16];
        std::snprintf(clock, sizeof clock, "%d:%02d", secs / 60, secs % 60);
        line += clock;
        line += orbiting_ ? "  ·  camera orbiting (pitch drawn live)" : "  ·  pitch drawn " + std::to_string(pitch_redraws_) + "×";
        float w = std::max(bold.measure(title, fs), reg.measure(line, sub)) + fs * 1.6f, h = fs * 2.6f;
        float x = (width() - w) / 2, y = height() * 0.03f;
        b.fill_round_rect(x, y, w, h, fs * 0.5f, pk::Color::rgba(253, 252, 249, 0.92));
        b.stroke_round_rect(x, y, w, h, fs * 0.5f, std::max(1.0f, fs / 18), pk::Color::hex("#2a2825"));
        bold.draw(b, title, fs, width() / 2.0f, y + h * 0.4f, pk::Color::hex("#2a2825"), pk::Align::Center);
        reg.draw(b, line, sub, width() / 2.0f, y + h * 0.76f, pk::Color::hex("#4d4a45"), pk::Align::Center,
                 pk::Baseline::Middle, sub * 0.04f);
    }
};

}  // namespace

int main(int argc, char** argv) {
    Hello app;
    return app.run(argc, argv, "hello.conf");
}
