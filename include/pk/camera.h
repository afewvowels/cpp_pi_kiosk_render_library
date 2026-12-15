// pk/camera.h - a perspective camera that turns 3D points into screen pixels, for drawing 3D
// scenes with the 2D batch (sorted back to front, like the soccer page's canvas).
//
// World coordinates are the soccer engine's: x along the pitch, y across it, z up. The camera
// looks from `pos` towards `target`; fov is the vertical field of view.
//
//     pk::Camera cam;
//     cam.look_at({0, -30, 18}, {0, 0, 0});
//     cam.set_screen(app.width(), app.height(), 50 * pk::PI / 180);
//     pk::Vec3 p = cam.project({x, y, z});   // p.x, p.y in pixels; p.z = depth (> near: visible)
#pragma once

#include "math.h"

namespace pk {

class Camera {
public:
    Vec3 pos{0, -10, 10}, target{0, 0, 0};
    Vec3 right{1, 0, 0}, up{0, 0, 1}, forward{0, 1, 0};   // the basis (filled by look_at)
    double focal = 800, cx = 640, cy = 360, near = 0.05;

    void look_at(const Vec3& from, const Vec3& to, const Vec3& world_up = {0, 0, 1});
    // focal length from the vertical field of view; the centre of the screen as the centre of view
    void set_screen(int width, int height, double fov_y_radians);
    Vec3 project(const Vec3& p) const;
    bool visible(const Vec3& projected) const { return projected.z > near; }
    // A short text that changes whenever the view does (rounded, so a camera that has settled
    // stops changing it): a Layer key for pictures that only depend on the camera.
    std::string key() const;
};

}  // namespace pk
