#pragma once

#include <iosfwd>

#include "core/color.hpp"
#include "render/camera.hpp"
#include "scene/hittable.hpp"

namespace render {

struct RenderSettings {
    int image_width = 400;
    double aspect_ratio = 16.0 / 9.0;
    int samples_per_pixel = 10;
    int max_depth = 5;
    int thread_count = 0; // 0 = auto
};

void render_to_ppm(const scene::Hittable& world,
                   const Camera& camera,
                   const RenderSettings& settings,
                   std::ostream& out);

} // namespace render
