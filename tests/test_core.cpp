// The parts that don't need a screen: settings files, colours, transforms, UTF-8 and the network
// runner (against a plain double-precision reference). Run: ctest, or build/pk_tests.
#include <pk/config.h>
#include <pk/math.h>
#include <pk/mlp.h>
#include <pk/text.h>

#include <cmath>
#include <cstdio>
#include <fstream>
#include <random>

static int fails = 0;
static void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) fails++;
}

static void test_config() {
    const char* path = "pk_test.conf";
    {
        std::ofstream f(path);
        f << "# a comment\n\nSIZE=\"\"\nCAM=\"stand overhead\"   # two cameras\nSCALE=0.75\nEVERY=3\n"
             "STATS=1\nexport NAME='Cube Cup'\nlower=yes\n";
    }
    pk::Config c;
    check(c.load_file(path), "a config.sh-style file loads");
    check(!c.has("SIZE") && c.integer("SIZE", 7) == 7, "an empty value means the default");
    check(c.list("CAM").size() == 2 && c.list("CAM")[1] == "overhead", "a quoted list with a comment after it");
    check(std::abs(c.number("SCALE") - 0.75) < 1e-12 && c.integer("EVERY") == 3, "numbers");
    check(c.flag("STATS") && c.flag("LOWER") && !c.flag("MISSING"), "flags (1 / yes), keys in any case");
    check(c.str("NAME") == "Cube Cup", "export and single quotes, like a shell");
    char a0[] = "prog", a1[] = "--scale=0.5", a2[] = "--first-to=1", a3[] = "other";
    char* argv[] = {a0, a1, a2, a3};
    c.load_args(4, argv);
    check(c.number("SCALE") == 0.5 && c.integer("FIRST_TO") == 1, "--key=value wins over the file (- becomes _)");
    check(c.rest().size() == 1 && c.rest()[0] == "other", "other arguments are left alone");
    {
        std::ofstream f(path);
        f << "NOT A SETTING\n";
    }
    pk::Config bad;
    check(!bad.load_file(path) && bad.error().find("line 1") != std::string::npos, "a bad line is reported with its number");
    std::remove(path);
    pk::Config none;
    check(none.load_file("no_such_file.conf"), "a missing file is fine (defaults)");
}

static void test_math() {
    pk::Color c = pk::Color::hex("#2973f2");
    check(c.r == 0x29 && c.g == 0x73 && c.b == 0xf2 && c.a == 255, "#2973f2");
    check(pk::Color::hex("#2973f280").a == 0x80 && pk::Color::hex("abc").g == 0xbb, "#rrggbbaa and #rgb");
    check(pk::Color::hex("nope").r == 255 && pk::Color::hex("nope").g == 0, "unreadable colours show up magenta");
    pk::Color d = c.shade(0.5);
    check(d.r == 21 && d.b == 121, "shade darkens");
    pk::Affine m = pk::Affine::translate(10, 0).then(pk::Affine::rotate((float)(pk::PI / 2)));
    pk::Vec2 p = m.apply({1, 0});
    check(std::abs(p.x) < 1e-5 && std::abs(p.y - 11) < 1e-5, "translate then rotate");
}

static void test_utf8() {
    auto cp = pk::utf8_decode("A·–✓\xff");
    check(cp.size() == 5 && cp[0] == 'A' && cp[1] == 0xb7 && cp[2] == 0x2013 && cp[3] == 0x2713 && cp[4] == 0xfffd,
          "UTF-8: 1, 2 and 3 byte characters, and a bad byte");
}

static void test_mlp() {
    // soccer's shape, smaller: 43 -> 64 -> 64 (swish) -> 21; checked against a double reference
    std::mt19937 rng(1);
    std::normal_distribution<float> N(0.0f, 0.3f);
    pk::Mlp net;
    int sizes[4] = {43, 64, 64, 21};
    for (int l = 0; l < 3; l++) {
        pk::Dense d;
        d.in = sizes[l];
        d.out = sizes[l + 1];
        d.act = l < 2 ? pk::Act::Swish : pk::Act::None;
        d.w.resize((size_t)d.in * d.out);
        d.b.resize(d.out);
        for (float& w : d.w) w = N(rng);
        for (float& b : d.b) b = N(rng);
        net.add(d);
    }
    const int rows = 10;
    std::vector<float> x(rows * 43), y(rows * 21);
    for (float& v : x) v = N(rng) * 3;
    net.forward(x.data(), rows, y.data());
    double worst = 0;
    for (int r = 0; r < rows; r++) {
        std::vector<double> a(x.begin() + r * 43, x.begin() + (r + 1) * 43);
        for (const pk::Dense& d : net.layers()) {
            std::vector<double> o(d.out);
            for (int j = 0; j < d.out; j++) {
                double s = d.b[j];
                for (int i = 0; i < d.in; i++) s += (double)d.w[(size_t)j * d.in + i] * a[i];
                o[j] = d.act == pk::Act::Swish ? s / (1 + std::exp(-s)) : s;
            }
            a = o;
        }
        for (int j = 0; j < 21; j++) worst = std::max(worst, std::abs(a[j] - y[r * 21 + j]));
    }
    char msg[128];
    std::snprintf(msg, sizeof msg, "10 rows at once match a double-precision reference (worst %.1e)", worst);
    check(worst < 1e-4, msg);
    check(net.save("pk_test.pkmlp"), "save");
    pk::Mlp back;
    check(back.load("pk_test.pkmlp") && back.inputs() == 43 && back.outputs() == 21, "load it back");
    std::vector<float> y2(rows * 21);
    back.forward(x.data(), rows, y2.data());
    check(y2 == y, "the loaded network gives identical answers");
    {
        std::ofstream f("pk_test.pkmlp", std::ios::binary | std::ios::trunc);
        f << "PKMLP1";
    }
    check(!back.load("pk_test.pkmlp") && !back.error().empty(), "a truncated file is refused with a message");
    std::remove("pk_test.pkmlp");
    float z[3] = {1, 3, 2};
    check(pk::softmax(z, 3) == 1 && std::abs(z[0] + z[1] + z[2] - 1) < 1e-6, "softmax");
}

int main() {
    test_config();
    test_math();
    test_utf8();
    test_mlp();
    std::printf(fails ? "%d FAILED\n" : "all passed\n", fails);
    return fails ? 1 : 0;
}
