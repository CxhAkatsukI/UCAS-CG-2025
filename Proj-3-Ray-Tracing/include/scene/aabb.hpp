#pragma once

#include <algorithm>

#include "core/ray.hpp"
#include "core/vec3.hpp"

namespace scene {

class AABB {
public:
    AABB() = default;
    AABB(const core::Vec3& a, const core::Vec3& b) : m_min(a), m_max(b) {}

    const core::Vec3& min() const { return m_min; }
    const core::Vec3& max() const { return m_max; }

    bool hit(const core::Ray& r, double t_min, double t_max) const {
        for (int a = 0; a < 3; ++a) {
            const double inv_d = 1.0 / r.direction()[a];
            double t0 = (m_min[a] - r.origin()[a]) * inv_d;
            double t1 = (m_max[a] - r.origin()[a]) * inv_d;
            if (inv_d < 0.0) {
                std::swap(t0, t1);
            }
            t_min = t0 > t_min ? t0 : t_min;
            t_max = t1 < t_max ? t1 : t_max;
            if (t_max <= t_min) {
                return false;
            }
        }
        return true;
    }

private:
    core::Vec3 m_min;
    core::Vec3 m_max;
};

inline AABB surrounding_box(const AABB& box0, const AABB& box1) {
    const core::Vec3 small(std::min(box0.min().x, box1.min().x),
                           std::min(box0.min().y, box1.min().y),
                           std::min(box0.min().z, box1.min().z));
    const core::Vec3 big(std::max(box0.max().x, box1.max().x),
                         std::max(box0.max().y, box1.max().y),
                         std::max(box0.max().z, box1.max().z));
    return AABB(small, big);
}

} // namespace scene
