# cpp_pi_kiosk_render_library

A small C++ library for rendering games or environments for a Raspberry Pi: full-screen pictures
that run all day on a Pi with a screen (exhibits, terrariums, galleries), drawn straight through the
GPU with OpenGL ES 3 instead of a web browser. The same code builds on Windows and Linux desktops,
so a project can be worked on at the desk and copied to a Pi when it's ready.

Made for Keith's Pi projects: the Cube Cup (Soccer Twos), the Noise Gallery and Urbs Vitrea.

![hello_kiosk: a pitch drawn once into a layer, shaded cubes, a museum plaque](docs/hello_kiosk.png)

## What's in it

| | |
|---|---|
| `pk::App` | the window or full screen, an OpenGL ES 3.0 context (desktop OpenGL 3.3 as a fallback), a fixed-step clock with smooth in-between frames, pauses, the internal resolution, stats, screenshots |
| `pk::Batch` | 2D drawing in pixels, like a canvas: polygons, lines, rectangles, rounded plaques, circles, gradients, pictures; one GL draw per texture change |
| `pk::Layer` | an offscreen picture: draw it once, reuse it every frame (`stale(key)` says when to redraw), with optional multisampling |
| `pk::Font` | TrueType text (DejaVu Sans and Sans Bold included), UTF-8, alignment, letter spacing |
| `pk::Effect` | a full-screen fragment shader (procedural pictures, backgrounds) |
| `pk::Camera`, `draw_box`, `draw_ground` | 3D views drawn with the 2D batch: perspective projection, flat-shaded boxes, ground polygons |
| `pk::Mlp` | runs a trained network (dense layers; swish, relu, tanh) with NEON on the Pi; `tools/export_mlp.py` writes one from a torch checkpoint |
| `pk::Config` | commented `config.sh`-style settings files (the same ones a shell script can `source`), plus `--KEY=value` |
| `kiosk/` | start a program at login on the Pi, from SSH, or with no desktop at all |

## Build it on the Pi

Raspberry Pi OS (64-bit recommended). A Pi 4 or 5.

    git clone https://github.com/afewvowels/cpp_pi_kiosk_render_library
    cd cpp_pi_kiosk_render_library
    ./build_pi.sh                     # installs libsdl2-dev and cmake if needed, builds, runs the tests
    ./kiosk/kiosk_run.sh build/examples/hello_kiosk/hello_kiosk --STATS=1

`kiosk_run.sh` works from an SSH session too: it finds the Pi's desktop and draws there. With no
desktop running at all (a console-only Pi), SDL draws straight to the screen.

## Build it on Windows

With Visual Studio 2022 (the C++ workload) installed, in PowerShell:

    .\build_windows.ps1
    .\build\examples\hello_kiosk\Release\hello_kiosk.exe --WINDOWED=1 --STATS=1

The first build downloads and compiles SDL2, which takes a few minutes.

## Settings every program understands

In its settings file (next to the program) or as `--KEY=value`:

| setting | |
|---|---|
| `WINDOWED=1` | a window instead of full screen (`WIDTH`, `HEIGHT`) |
| `RENDER_WIDTH=1280` | draw at this width and let the screen stretch it (0 = the screen's width). A Pi 4 can't fill a 4K screen at 60 fps; 1280 or 1920 is the sweet spot |
| `MSAA=2` | smoother edges on the live picture (0 = off, 2, 4; on a Pi 4, 4 costs ~10 fps when everything moves) |
| `LAYER_MSAA=4` | smoother edges in saved layers (`layer_msaa()`; drawn once, so cheap) |
| `VSYNC=1` | wait for the screen's refresh (0 = as fast as possible) |
| `STATS=1` | frame rate and timings in the corner (key S) |
| `SCREENSHOT=out.png` | save a picture after `SCREENSHOT_FRAMES` frames (default 120) and quit |
| `GL=es` / `GL=desktop` | force the kind of OpenGL context |
| `--config=file` | read another settings file |

Keys: Esc or Q quits, S toggles the stats, F12 saves a screenshot next to the program.

## A program of your own

    # CMakeLists.txt
    cmake_minimum_required(VERSION 3.16)
    project(my_exhibit CXX)
    include(FetchContent)
    FetchContent_Declare(pk GIT_REPOSITORY https://github.com/afewvowels/cpp_pi_kiosk_render_library GIT_TAG main)
    FetchContent_MakeAvailable(pk)
    pk_add_app(my_exhibit main.cpp)
    pk_add_config(my_exhibit ${CMAKE_CURRENT_SOURCE_DIR}/my_exhibit.conf)

(or `add_subdirectory(../cpp_pi_kiosk_render_library pk)` with the two checked out side by side.)

```cpp
#include <pk/pk.h>

struct MyExhibit : pk::App {
    pk::Layer background;
    void update(double dt) override { /* the world moves on: sim_hz() steps a second (50) */ }
    void render(double alpha) override {
        pk::Batch& b = batch();
        if (background.stale("v1")) {            // drawn once, then copied in every frame
            background.resize(width(), height());
            background.begin(b);
            b.fill_rect_gradient(0, 0, width(), height(), pk::Color::hex("#2b2f3a"), pk::Color::hex("#14161c"));
            background.end(b);
        }
        b.image(background.texture(), 0, 0, width(), height());
        font(true).draw(b, "Hello, Pi", 48, width() / 2.0f, height() / 2.0f, pk::Color(255, 255, 255),
                        pk::Align::Center);
    }
};

int main(int argc, char** argv) { MyExhibit app; return app.run(argc, argv, "my_exhibit.conf"); }
```

`pk_add_app` copies the fonts next to the program; `pk_add_config` copies the settings file there the
first time only, so edits made on the Pi are kept when you rebuild.

## Running a trained brain

    python tools/export_mlp.py runs\desktop\latest.pt soccer.pkmlp --preset soccer

```cpp
pk::Mlp brain;
if (!brain.load("soccer.pkmlp")) std::puts(brain.error().c_str());
brain.forward(obs.data(), players, logits.data());   // all players in one pass over the weights
```

## Start at login

    ./kiosk/install_autostart.sh hello ~/cpp_pi_kiosk_render_library/build/examples/hello_kiosk/hello_kiosk

## Notes

- Drawing goes through one internal canvas when `RENDER_WIDTH` is smaller than the screen or `MSAA`
  is on; the stats are drawn after it, at the screen's own resolution, so they stay sharp.
- Layers keep premultiplied colour; `Batch` blends them correctly.
- Checked so far: built with every warning on, tests pass, and the examples render correctly
  through Mesa in software (OpenGL ES 3.2 and desktop OpenGL 4.5) with no screen attached. Not yet
  run on a Pi or on Windows.

## Third-party

- [stb](https://github.com/nothings/stb) `stb_truetype`, `stb_image`, `stb_image_write` (public domain / MIT), in `third_party/stb`
- Khronos OpenGL ES 3 headers (Apache 2.0 / MIT), in `third_party/khronos`
- DejaVu fonts (free license, `assets/fonts/LICENSE_DEJAVU`)
- SDL2 (zlib license), installed or downloaded by CMake

The library itself is in the public domain (see LICENSE).
