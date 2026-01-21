#pragma once

#include <cmath>
#include <random>

#include "core/ray.hpp"
#include "core/vec3.hpp"

namespace render {

inline double degrees_to_radians(double degrees) {
    constexpr double pi = 3.1415926535897932385;
    return degrees * pi / 180.0;
}

class Camera {
public:
    Camera(const core::Vec3& look_from,
           const core::Vec3& look_at,
           const core::Vec3& vup,
           double vertical_fov,
           double aspect_ratio,
           double aperture = 0.0,
           double focus_dist = 1.0)
        : m_lens_radius(aperture * 0.5) {
        const double theta = degrees_to_radians(vertical_fov);
        const double h = std::tan(theta / 2.0);
        const double viewport_height = 2.0 * h;
        const double viewport_width = aspect_ratio * viewport_height;

        m_w = core::normalize(look_from - look_at);
        m_u = core::normalize(core::cross(vup, m_w));
        m_v = core::cross(m_w, m_u);

        m_origin = look_from;
        m_horizontal = focus_dist * viewport_width * m_u;
        m_vertical = focus_dist * viewport_height * m_v;
        m_lower_left_corner = m_origin - m_horizontal / 2.0 - m_vertical / 2.0 - focus_dist * m_w;
    }

    core::Ray get_ray(double u, double v) const {
        const core::Vec3 rd = m_lens_radius * random_in_unit_disk();
        const core::Vec3 offset = m_u * rd.x + m_v * rd.y;
        return core::Ray(m_origin + offset,
                         m_lower_left_corner + u * m_horizontal + v * m_vertical - m_origin - offset);
    }

private:
    static core::Vec3 random_in_unit_disk() {
        static thread_local std::mt19937 engine(std::random_device{}());
        static thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
        while (true) {
            const core::Vec3 p(dist(engine) * 2.0 - 1.0, dist(engine) * 2.0 - 1.0, 0.0);
            if (p.length_squared() >= 1.0) {
                continue;
            }
            return p;
        }
    }

    core::Vec3 m_origin;
    core::Vec3 m_horizontal;
    core::Vec3 m_vertical;
    core::Vec3 m_lower_left_corner;
    core::Vec3 m_u;
    core::Vec3 m_v;
    core::Vec3 m_w;
    double m_lens_radius = 0.0;
};

} // namespace render
