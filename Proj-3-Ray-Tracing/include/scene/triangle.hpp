#pragma once

#include <algorithm>
#include <cmath>
#include <memory>

#include "core/ray.hpp"
#include "core/vec3.hpp"
#include "scene/aabb.hpp"
#include "scene/hittable.hpp"

namespace scene {

class Triangle : public Hittable {
public:
    Triangle(const core::Vec3& a, const core::Vec3& b, const core::Vec3& c, std::shared_ptr<const material::Material> mat)
        : m_v0(a), m_v1(b), m_v2(c), m_material(std::move(mat)) {
        m_normal = core::normalize(core::cross(m_v1 - m_v0, m_v2 - m_v0));
        compute_bounds();
    }

    bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const override {
        // Moller-Trumbore intersection
        const core::Vec3 edge1 = m_v1 - m_v0;
        const core::Vec3 edge2 = m_v2 - m_v0;
        const core::Vec3 pvec = core::cross(r.direction(), edge2);
        const double det = core::dot(edge1, pvec);
        if (fabs(det) < 1e-10) return false;
        const double inv_det = 1.0 / det;

        const core::Vec3 tvec = r.origin() - m_v0;
        const double u = core::dot(tvec, pvec) * inv_det;
        if (u < 0.0 || u > 1.0) return false;

        const core::Vec3 qvec = core::cross(tvec, edge1);
        const double v = core::dot(r.direction(), qvec) * inv_det;
        if (v < 0.0 || u + v > 1.0) return false;

        const double t = core::dot(edge2, qvec) * inv_det;
        if (t < t_min || t > t_max) return false;

        record.t = t;
        record.point = r.at(t);
        record.set_face_normal(r, m_normal);
        record.u = u;
        record.v = v;
        record.mat = m_material;
        return true;
    }

    bool bounding_box(double /*time0*/, double /*time1*/, AABB& output_box) const override {
        output_box = m_bounds;
        return true;
    }

private:
    void compute_bounds() {
        const double min_x = std::min({m_v0.x, m_v1.x, m_v2.x});
        const double min_y = std::min({m_v0.y, m_v1.y, m_v2.y});
        const double min_z = std::min({m_v0.z, m_v1.z, m_v2.z});
        const double max_x = std::max({m_v0.x, m_v1.x, m_v2.x});
        const double max_y = std::max({m_v0.y, m_v1.y, m_v2.y});
        const double max_z = std::max({m_v0.z, m_v1.z, m_v2.z});
        const double eps = 1e-4;
        m_bounds = AABB(core::Vec3(min_x - eps, min_y - eps, min_z - eps),
                        core::Vec3(max_x + eps, max_y + eps, max_z + eps));
    }

    core::Vec3 m_v0;
    core::Vec3 m_v1;
    core::Vec3 m_v2;
    core::Vec3 m_normal;
    std::shared_ptr<const material::Material> m_material;
    AABB m_bounds;
};

} // namespace scene
