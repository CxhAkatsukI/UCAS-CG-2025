#pragma once

#include <cmath>

#include <memory>

#include "core/ray.hpp"
#include "scene/hittable.hpp"

namespace scene {

inline void get_sphere_uv(const core::Vec3& p, double& u, double& v) {
    constexpr double pi = 3.1415926535897932385;
    const double theta = std::acos(-p.y);
    const double phi = std::atan2(-p.z, p.x) + pi;
    u = phi / (2.0 * pi);
    v = theta / pi;
}

class Sphere : public Hittable {
public:
    Sphere(const core::Vec3& center, double radius, std::shared_ptr<const material::Material> mat)
        : m_center(center), m_radius(radius), m_material(std::move(mat)) {}

    bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const override {
        const core::Vec3 oc = r.origin() - m_center;
        const double a = r.direction().length_squared();
        const double half_b = core::dot(oc, r.direction());
        const double c = oc.length_squared() - m_radius * m_radius;

        const double discriminant = half_b * half_b - a * c;
        if (discriminant < 0.0) {
            return false;
        }

        const double sqrt_disc = std::sqrt(discriminant);
        double root = (-half_b - sqrt_disc) / a;
        if (root < t_min || root > t_max) {
            root = (-half_b + sqrt_disc) / a;
            if (root < t_min || root > t_max) {
                return false;
            }
        }

        record.t = root;
        record.point = r.at(record.t);
        const core::Vec3 outward = (record.point - m_center) / m_radius;
        record.set_face_normal(r, outward);
        get_sphere_uv(outward, record.u, record.v);
        record.mat = m_material;
        return true;
    }

    const core::Vec3& center() const { return m_center; }
    double radius() const { return m_radius; }

    bool bounding_box(double /*time0*/, double /*time1*/, scene::AABB& output_box) const override {
        const core::Vec3 radius_vec(m_radius, m_radius, m_radius);
        output_box = scene::AABB(m_center - radius_vec, m_center + radius_vec);
        return true;
    }

private:
    core::Vec3 m_center;
    double m_radius;
    std::shared_ptr<const material::Material> m_material;
};

} // namespace scene
