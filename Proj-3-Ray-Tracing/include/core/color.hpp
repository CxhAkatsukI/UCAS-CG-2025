#pragma once

#include <algorithm>
#include <cmath>

#include "core/vec3.hpp"

namespace core {

using Color = Vec3;

inline Color clamp_color(const Color& c, double min_value = 0.0, double max_value = 1.0) {
    return Color(
        std::min(std::max(c.x, min_value), max_value),
        std::min(std::max(c.y, min_value), max_value),
        std::min(std::max(c.z, min_value), max_value)
    );
}

inline Color linear_to_gamma(const Color& c, double gamma = 2.2) {
    const double inv_gamma = 1.0 / gamma;
    return Color(
        std::pow(std::max(c.x, 0.0), inv_gamma),
        std::pow(std::max(c.y, 0.0), inv_gamma),
        std::pow(std::max(c.z, 0.0), inv_gamma)
    );
}

} // namespace core
