// pk/draw3d.h - simple 3D drawing on top of the 2D batch and a Camera: flat-shaded boxes and
// ground polygons, the way the soccer page draws its cubes (painter's order is up to you: draw
// far things first; Camera::project(...).z is the depth to sort by).
#pragma once

#include <vector>

#include "batch.h"
#include "camera.h"

namespace pk {

struct Box {
    Vec3 center;                 // the middle of the bottom face is center - (0, 0, half.z)
    Vec3 half{0.5, 0.5, 0.5};    // half sizes along the box's own x, y and z
    double yaw = 0;              // turn around z, radians (0: the box's y axis is the world's y)
    Color color;
    Color outline{20, 20, 26, 140};
    float outline_width = 1;     // 0: no outline
};

// The faces you can see, lit from `light` (a direction towards the light), one fill each.
// Returns how many faces it drew (at most three).
int draw_box(Batch& b, const Camera& cam, const Box& box, Vec3 light = Vec3(-0.4, -0.6, 1.0));

// A polygon on the ground (z = height): world points, projected and filled (and outlined).
void draw_ground(Batch& b, const Camera& cam, const std::vector<Vec3>& pts, Color fill, Color line = Color(0, 0, 0, 0),
                 float line_width = 0);

// A line in 3D, projected (width in pixels).
void draw_line3d(Batch& b, const Camera& cam, Vec3 a, Vec3 c, float width, Color col);

}  // namespace pk
