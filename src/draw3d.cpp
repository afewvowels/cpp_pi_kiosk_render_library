#include "pk/draw3d.h"

#include <algorithm>
#include <cmath>

namespace pk {

int draw_box(Batch& b, const Camera& cam, const Box& box, Vec3 light) {
    double c = std::cos(box.yaw), s = std::sin(box.yaw);
    // the box's axes in the world
    Vec3 ax(c * box.half.x, -s * box.half.x, 0), ay(s * box.half.y, c * box.half.y, 0), az(0, 0, box.half.z);
    Vec3 nx = ax.normalized(), ny = ay.normalized(), nz(0, 0, 1);
    struct Face { Vec3 n; int sx, sy, sz; };   // which side of each axis
    const Face faces[6] = {{nx, 1, 0, 0}, {nx * -1, -1, 0, 0}, {ny, 0, 1, 0},
                           {ny * -1, 0, -1, 0}, {nz, 0, 0, 1}, {nz * -1, 0, 0, -1}};
    Vec3 L = light.normalized();
    int drawn = 0;
    for (const Face& f : faces) {
        Vec3 fc = box.center + ax * f.sx + ay * f.sy + az * f.sz;
        if (f.n.dot(cam.pos - fc) <= 0) continue;   // facing away
        // the face's corners: the two axes it doesn't sit on, around it
        Vec3 u, v;
        if (f.sx) { u = ay; v = az; }
        else if (f.sy) { u = ax; v = az; }
        else { u = ax; v = ay; }
        Vec3 corners[4] = {fc - u - v, fc + u - v, fc + u + v, fc - u + v};
        Vec2 p[4];
        bool ok = true;
        for (int i = 0; i < 4; i++) {
            Vec3 q = cam.project(corners[i]);
            if (q.z <= cam.near) ok = false;
            p[i] = Vec2((float)q.x, (float)q.y);
        }
        if (!ok) continue;
        double k = 0.62 + 0.38 * std::max(0.0, f.n.dot(L));
        b.fill_poly(p, 4, box.color.shade(k));
        if (box.outline_width > 0 && box.outline.a) b.stroke_poly(p, 4, box.outline_width, box.outline, true);
        drawn++;
    }
    return drawn;
}

void draw_ground(Batch& b, const Camera& cam, const std::vector<Vec3>& pts, Color fill, Color line, float lw) {
    std::vector<Vec2> p;
    p.reserve(pts.size());
    for (const Vec3& q : pts) {
        Vec3 s = cam.project(q);
        p.push_back(Vec2((float)s.x, (float)s.y));
    }
    if (fill.a) b.fill_poly(p.data(), (int)p.size(), fill);
    if (lw > 0 && line.a) b.stroke_poly(p.data(), (int)p.size(), lw, line, true);
}

void draw_line3d(Batch& b, const Camera& cam, Vec3 a, Vec3 c, float width, Color col) {
    Vec3 p = cam.project(a), q = cam.project(c);
    if (p.z <= cam.near && q.z <= cam.near) return;
    b.line(Vec2((float)p.x, (float)p.y), Vec2((float)q.x, (float)q.y), width, col);
}

}  // namespace pk
