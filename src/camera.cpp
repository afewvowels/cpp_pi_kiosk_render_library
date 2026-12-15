#include "pk/camera.h"

#include <cstdio>
#include <string>

namespace pk {

void Camera::look_at(const Vec3& from, const Vec3& to, const Vec3& world_up) {
    pos = from;
    target = to;
    forward = (to - from).normalized();
    right = forward.cross(world_up).normalized();
    if (right.length() < 1e-9) right = Vec3(1, 0, 0);   // looking straight down: keep x to the right
    up = right.cross(forward).normalized();
}

void Camera::set_screen(int width, int height, double fov_y) {
    cx = width / 2.0;
    cy = height / 2.0;
    focal = (height / 2.0) / std::tan(fov_y / 2.0);
}

Vec3 Camera::project(const Vec3& p) const {
    Vec3 d = p - pos;
    double z = d.dot(forward);
    double zz = z > near ? z : near;   // behind the camera: squashed onto the near plane
    return {cx + focal * d.dot(right) / zz, cy - focal * d.dot(up) / zz, z};
}

std::string Camera::key() const {
    char buf[256];
    std::snprintf(buf, sizeof buf, "%.4f %.4f %.4f|%.4f %.4f %.4f|%.1f %.1f %.1f",
                  pos.x, pos.y, pos.z, forward.x, forward.y, forward.z, focal, cx, cy);
    return buf;
}

}  // namespace pk
