#include "pk/app.h"

#include <SDL.h>

#include <algorithm>
#include <cstdio>
#include <ctime>
#include <fstream>
#include <vector>

#include "pk/gl.h"
#include "stb_image_write.h"

#ifndef PK_SOURCE_ASSETS
#define PK_SOURCE_ASSETS ""
#endif

namespace pk {

App::App() = default;

App::~App() {
    // GL objects first, while the context still exists
    font_.reset();
    bold_.reset();
    canvas_.reset();
    batch_.reset();
    if (gl_) SDL_GL_DeleteContext(gl_);
    if (window_) SDL_DestroyWindow(window_);
    SDL_Quit();
}

static bool file_exists(const std::string& p) { return std::ifstream(p).good(); }

std::string App::asset(const std::string& rel) const {
    for (const std::string& base : {exe_dir_ + "assets/", exe_dir_ + "../assets/", std::string(PK_SOURCE_ASSETS)}) {
        if (base.empty()) continue;
        std::string p = base + rel;
        if (file_exists(p)) return p;
    }
    return exe_dir_ + "assets/" + rel;
}

Font& App::font(bool bold) {
    auto& f = bold ? bold_ : font_;
    if (!f) f = std::make_unique<Font>(asset(bold ? "fonts/DejaVuSans-Bold.ttf" : "fonts/DejaVuSans.ttf"));
    return *f;
}

void App::pause_for(double seconds) { pause_until_ = std::max(pause_until_, wall_ + seconds); }
bool App::paused() const { return wall_ < pause_until_; }

bool App::open_window() {
    SDL_SetMainReady();   // the program's own main() is fine (no SDL_main needed, also on Windows)
    if (SDL_Init(SDL_INIT_VIDEO) != 0) {
        std::fprintf(stderr, "pk: SDL can't start the video: %s\n", SDL_GetError());
        return false;
    }
    bool windowed = config_.flag("WINDOWED");
    std::string want = config_.str("GL", "auto");
    Uint32 flags = SDL_WINDOW_OPENGL | SDL_WINDOW_ALLOW_HIGHDPI;
    flags |= windowed ? SDL_WINDOW_RESIZABLE : SDL_WINDOW_FULLSCREEN_DESKTOP;
    int ww = config_.integer("WIDTH", 1280), wh = config_.integer("HEIGHT", 720);

    struct Try { bool desktop; int major, minor; };
    std::vector<Try> tries;
    if (want != "desktop") tries.push_back({false, 3, 0});
    if (want != "es") tries.push_back({true, 3, 3});
    for (const Try& t : tries) {
        SDL_GL_ResetAttributes();
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, t.desktop ? SDL_GL_CONTEXT_PROFILE_CORE : SDL_GL_CONTEXT_PROFILE_ES);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, t.major);
        SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, t.minor);
        SDL_GL_SetAttribute(SDL_GL_DOUBLEBUFFER, 1);
        SDL_GL_SetAttribute(SDL_GL_RED_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_GREEN_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_BLUE_SIZE, 8);
        SDL_GL_SetAttribute(SDL_GL_DEPTH_SIZE, 0);
        window_ = SDL_CreateWindow(config_.str("TITLE", "pk").c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                   ww, wh, flags);
        if (!window_) continue;
        gl_ = SDL_GL_CreateContext(window_);
        if (gl_) {
            gl_desktop = t.desktop;
            break;
        }
        SDL_DestroyWindow(window_);
        window_ = nullptr;
    }
    if (!window_ || !gl_) {
        std::fprintf(stderr, "pk: couldn't get an OpenGL ES 3.0 or OpenGL 3.3 context: %s\n", SDL_GetError());
        return false;
    }
    if (const char* missing = load_gl()) {
        std::fprintf(stderr, "pk: the GL driver has no %s\n", missing);
        return false;
    }
    SDL_GL_SetSwapInterval(config_.flag("VSYNC", true) ? 1 : 0);
    if (!windowed) SDL_ShowCursor(SDL_DISABLE);
    SDL_DisableScreenSaver();
    std::printf("pk: %s, %s on %s (%s)\n", SDL_GetCurrentVideoDriver(), (const char*)glGetString(GL_VERSION),
                (const char*)glGetString(GL_RENDERER), gl_desktop ? "desktop GL" : "GL ES");
    return true;
}

void App::resize_targets() {
    SDL_GL_GetDrawableSize(window_, &screen_w_, &screen_h_);
    int rw = config_.integer("RENDER_WIDTH", 0);
    if (rw > 0 && rw < screen_w_) {
        draw_w_ = rw;
        draw_h_ = std::max(1, (int)std::lround((double)screen_h_ * rw / screen_w_));
    } else {
        draw_w_ = screen_w_;
        draw_h_ = screen_h_;
    }
    int msaa = config_.integer("MSAA", 2);
    if (draw_w_ != screen_w_ || msaa > 0) {
        if (!canvas_) canvas_ = std::make_unique<Layer>();
        canvas_->resize(draw_w_, draw_h_, msaa);
    } else {
        canvas_.reset();
    }
}

bool App::save_screenshot(const std::string& path) {
    batch_->flush();
    glFinish();
    int w = screen_w_, h = screen_h_;
    std::vector<uint8_t> px((size_t)w * h * 4), row((size_t)w * 4);
    glPixelStorei(GL_PACK_ALIGNMENT, 1);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
    for (int y = 0; y < h / 2; y++) {   // GL's rows run bottom up
        std::copy_n(&px[(size_t)y * w * 4], w * 4, row.begin());
        std::copy_n(&px[(size_t)(h - 1 - y) * w * 4], w * 4, &px[(size_t)y * w * 4]);
        std::copy_n(row.begin(), w * 4, &px[(size_t)(h - 1 - y) * w * 4]);
    }
    for (size_t i = 3; i < px.size(); i += 4) px[i] = 255;
    bool ok = stbi_write_png(path.c_str(), w, h, 4, px.data(), w * 4) != 0;
    std::printf("pk: %s %s\n", ok ? "saved" : "couldn't save", path.c_str());
    return ok;
}

void App::handle(const SDL_Event& e) {
    if (e.type == SDL_QUIT) running_ = false;
    if (e.type == SDL_KEYDOWN && !e.key.repeat) {
        SDL_Keycode k = e.key.keysym.sym;
        if (k == SDLK_ESCAPE || k == SDLK_q) running_ = false;
        else if (k == SDLK_s) show_stats_ = !show_stats_;
        else if (k == SDLK_F12) want_shot_ = true;
        on_key((int)k);
    }
    if (e.type == SDL_WINDOWEVENT && e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
        resize_targets();
        on_resize(draw_w_, draw_h_);
    }
}

void App::draw_stats() {
    char line1[96], line2[128];
    std::snprintf(line1, sizeof line1, "%.0f fps   worst frame %.0f ms", stats_.fps, stats_.worst_ms);
    std::snprintf(line2, sizeof line2, "update %.1f ms   draw %.1f ms   %d x %d -> %d x %d", stats_.update_ms,
                  stats_.render_ms, draw_w_, draw_h_, screen_w_, screen_h_);
    float px = std::max(12.0f, screen_h_ * 0.016f), pad = px * 0.5f;
    Font& f = font();
    float w = std::max(f.measure(line1, px), f.measure(line2, px)) + pad * 2, h = px * 2.6f + pad * 2;
    float x = pad, y = screen_h_ - h - pad;
    batch_->fill_round_rect(x, y, w, h, pad * 0.6f, Color(0, 0, 0, 160));
    f.draw(*batch_, line1, px, x + pad, y + pad + px * 0.6f, Color(255, 255, 255));
    f.draw(*batch_, line2, px, x + pad, y + pad + px * 1.9f, Color(255, 255, 255));
}

int App::run(int argc, char** argv, const std::string& config_path) {
    char* base = SDL_GetBasePath();
    exe_dir_ = base ? base : "";
    SDL_free(base);
    std::string cfg = config_path;
    if (!cfg.empty() && !file_exists(cfg) && file_exists(exe_dir_ + cfg)) cfg = exe_dir_ + cfg;
    for (int i = 1; i < argc; i++) {   // --config=other.conf picks another file
        std::string a = argv[i];
        if (a.rfind("--config=", 0) == 0) cfg = a.substr(9);
    }
    if (!cfg.empty() && !config_.load_file(cfg)) {
        std::fprintf(stderr, "pk: %s\n", config_.error().c_str());
        return 2;
    }
    config_.load_args(argc, argv);
    show_stats_ = config_.flag("STATS");
    if (!open_window()) return 1;
    batch_ = std::make_unique<Batch>();
    resize_targets();
    setup();

    const double freq = (double)SDL_GetPerformanceFrequency();
    Uint64 t_prev = SDL_GetPerformanceCounter(), t_stats = t_prev;
    double acc = 0, sum_update = 0, sum_render = 0, worst = 0;
    int frames = 0, total_frames = 0;
    std::string shot = config_.str("SCREENSHOT");
    int shot_frames = config_.integer("SCREENSHOT_FRAMES", 120);

    while (running_) {
        SDL_Event e;
        while (SDL_PollEvent(&e)) handle(e);
        Uint64 t_now = SDL_GetPerformanceCounter();
        double dt = (t_now - t_prev) / freq;
        t_prev = t_now;
        worst = std::max(worst, dt);
        wall_ += std::min(dt, 0.25);

        // ---- simulation: fixed steps, never more than a quarter second to catch up
        Uint64 t0 = SDL_GetPerformanceCounter();
        double step = 1.0 / sim_hz_;
        if (!paused()) {
            acc += std::min(dt, 0.25);
            int n = 0;
            while (acc >= step && n < 16) {
                update(step);
                time_ += step;
                acc -= step;
                n++;
                if (paused()) { acc = 0; break; }   // update() asked for a pause: hold still now
            }
        }
        double alpha = paused() ? 1.0 : std::min(1.0, acc / step);
        Uint64 t1 = SDL_GetPerformanceCounter();

        // ---- drawing: into the internal canvas (if any), then onto the screen
        batch_->begin(draw_w_, draw_h_);
        if (canvas_) {
            canvas_->begin(*batch_, Color(0, 0, 0, 255));
            render(alpha);
            canvas_->end(*batch_);
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, screen_w_, screen_h_);
            batch_->set_target(screen_w_, screen_h_);
            Texture& t = const_cast<Texture&>(canvas_->texture());
            bool pm = t.premultiplied;
            t.premultiplied = false;   // the canvas is opaque: copy it straight
            batch_->image(t, 0, 0, (float)screen_w_, (float)screen_h_);
            batch_->flush();
            t.premultiplied = pm;
        } else {
            glBindFramebuffer(GL_FRAMEBUFFER, 0);
            glViewport(0, 0, screen_w_, screen_h_);
            glClearColor(0, 0, 0, 1);
            glClear(GL_COLOR_BUFFER_BIT);
            render(alpha);
            batch_->set_target(screen_w_, screen_h_);
        }
        if (show_stats_) draw_stats();
        batch_->flush();
        Uint64 t2 = SDL_GetPerformanceCounter();

        total_frames++;
        if (want_shot_) {
            want_shot_ = false;
            char name[64];
            std::time_t now = std::time(nullptr);
            std::strftime(name, sizeof name, "screenshot-%Y%m%d-%H%M%S.png", std::localtime(&now));
            save_screenshot(exe_dir_ + name);
        }
        if (!shot.empty() && total_frames >= shot_frames) {
            save_screenshot(shot);
            running_ = false;
        }
        SDL_GL_SwapWindow(window_);

        sum_update += (t1 - t0) / freq;
        sum_render += (t2 - t1) / freq;
        frames++;
        double since = (t_now - t_stats) / freq;
        if (since >= 1.0) {
            stats_.fps = frames / since;
            stats_.worst_ms = worst * 1000;
            stats_.update_ms = sum_update / frames * 1000;
            stats_.render_ms = sum_render / frames * 1000;
            frames = 0;
            sum_update = sum_render = worst = 0;
            t_stats = t_now;
            if (config_.flag("STATS_LOG"))
                std::printf("pk: %.0f fps, worst %.0f ms, update %.2f ms, draw %.2f ms\n", stats_.fps, stats_.worst_ms,
                            stats_.update_ms, stats_.render_ms);
        }
    }
    return 0;
}

}  // namespace pk
