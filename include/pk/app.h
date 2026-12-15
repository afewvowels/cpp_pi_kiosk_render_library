// pk/app.h - a full-screen app that runs all day: window and GL context, a fixed-step clock,
// the frame loop, the internal resolution, stats and screenshots.
//
//     struct MyApp : pk::App {
//         void setup() override { ... }                 // GL is ready here: make fonts, layers
//         void update(double dt) override { ... }       // fixed steps (sim_hz a second)
//         void render(double alpha) override { ... }    // alpha 0..1: how far into the next step
//     };
//     int main(int argc, char** argv) { MyApp app; return app.run(argc, argv, "my.conf"); }
//
// Settings every app understands (in its config file or as --KEY=value):
//   WINDOWED=1        a 1280x720 window instead of full screen (for working on a desktop)
//   WIDTH, HEIGHT     window size with WINDOWED=1
//   RENDER_WIDTH=1280 draw at this width and let the screen stretch it (0 = the screen's own width).
//                     A 4K screen on a Pi 4 is far too many pixels; 1280 or 1920 is the sweet spot.
//   MSAA=2            smoother edges on the live picture (multisampling: 0 = off, 2, 4)
//   LAYER_MSAA=4      smoother edges in saved layers (they're drawn once, so 4 costs little)
//   VSYNC=1           wait for the screen's refresh (0 = as fast as possible, for benchmarks)
//   STATS=1           frame rate and timings in the corner
//   SCREENSHOT=path   save a PNG after SCREENSHOT_FRAMES frames (default 120) and quit: for checking
//                     a build without a screen (with SDL_VIDEODRIVER=offscreen or under xvfb)
//   GL=es / desktop   force the kind of context (default: try OpenGL ES 3.0, then desktop 3.3)
// Keys: Esc or Q quits, S toggles the stats, F12 saves a screenshot next to the program.
#pragma once

#include <memory>
#include <string>

#include "batch.h"
#include "config.h"
#include "layer.h"
#include "text.h"

struct SDL_Window;
union SDL_Event;

namespace pk {

struct FrameStats {
    double fps = 0, worst_ms = 0, update_ms = 0, render_ms = 0, steps = 0;
};

class App {
public:
    App();
    virtual ~App();

    // Reads the config file (missing is fine), then the command line, opens the screen and runs
    // until quit. Returns the process exit code.
    int run(int argc, char** argv, const std::string& config_path);

    virtual void setup() {}
    virtual void update(double /*dt*/) {}
    virtual void render(double /*alpha*/) {}
    virtual void on_key(int /*sdl_keycode*/) {}
    virtual void on_resize(int /*w*/, int /*h*/) {}

    // ---- for use inside the callbacks
    Batch& batch() { return *batch_; }
    Config& config() { return config_; }
    int width() const { return draw_w_; }     // the drawing size in pixels (after RENDER_WIDTH)
    int height() const { return draw_h_; }
    int screen_width() const { return screen_w_; }
    int screen_height() const { return screen_h_; }
    double time() const { return time_; }      // seconds since start, by the simulation clock
    double sim_hz() const { return sim_hz_; }
    // the multisampling for layers (LAYER_MSAA): pass it to Layer::resize
    int layer_msaa() const { return config_.integer("LAYER_MSAA", 4); }
    void set_sim_hz(double hz) { sim_hz_ = hz; }
    // Hold the simulation still (render keeps running): for "show the goal for 1.5 s" pauses.
    void pause_for(double seconds);
    bool paused() const;
    const FrameStats& stats() const { return stats_; }
    void quit() { running_ = false; }
    // The library's own folder of assets (fonts), found next to the program or in the source tree.
    std::string asset(const std::string& relative) const;
    // A ready font (DejaVu Sans; bold = DejaVu Sans Bold), shared by everything in the app.
    Font& font(bool bold = false);
    bool save_screenshot(const std::string& png_path);

private:
    bool open_window();
    void handle(const SDL_Event& e);
    void draw_stats();
    void resize_targets();

    Config config_;
    SDL_Window* window_ = nullptr;
    void* gl_ = nullptr;
    std::unique_ptr<Batch> batch_;
    std::unique_ptr<Layer> canvas_;   // the internal resolution (when RENDER_WIDTH is smaller)
    std::unique_ptr<Font> font_, bold_;
    FrameStats stats_;
    std::string exe_dir_;
    int screen_w_ = 0, screen_h_ = 0, draw_w_ = 0, draw_h_ = 0;
    double sim_hz_ = 50, time_ = 0, pause_until_ = 0, wall_ = 0;
    bool running_ = true, show_stats_ = false, want_shot_ = false;
};

}  // namespace pk
