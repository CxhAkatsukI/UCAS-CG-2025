#pragma once

#include <memory>

#include "core/ray.hpp"
#include "scene/aabb.hpp"

namespace material {
class Material;
}

namespace scene {

struct HitRecord {
    core::Vec3 point;
    core::Vec3 normal;
    double t = 0.0;
    bool front_face = true;
    double u = 0.0;
    double v = 0.0;
    std::shared_ptr<const material::Material> mat;

    void set_face_normal(const core::Ray& r, const core::Vec3& outward_normal) {
        front_face = core::dot(r.direction(), outward_normal) < 0;
        normal = front_face ? outward_normal : -outward_normal;
    }
};

class Hittable {
public:
    virtual ~Hittable() = default;
    virtual bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const = 0;
    virtual bool bounding_box(double time0, double time1, AABB& output_box) const = 0;
};

} // namespace scene
