#pragma once

#include <memory>
#include <string>
#include <vector>

#include "scene/bvh.hpp"
#include "scene/triangle.hpp"

namespace scene {

class TriangleMesh : public Hittable {
public:
    TriangleMesh() = default;

    TriangleMesh(std::vector<std::shared_ptr<Triangle>> triangles);

    static std::shared_ptr<TriangleMesh> from_obj(const std::string& path,
                                                 std::shared_ptr<const material::Material> mat,
                                                 double scale = 1.0,
                                                 const core::Vec3& offset = core::Vec3(0.0, 0.0, 0.0));

    static std::shared_ptr<TriangleMesh> make_box(const core::Vec3& min,
                                                  const core::Vec3& max,
                                                  std::shared_ptr<const material::Material> mat);

    bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const override;
    bool bounding_box(double time0, double time1, AABB& output_box) const override;

private:
    void build_bvh();

    std::vector<std::shared_ptr<Triangle>> m_triangles;
    std::shared_ptr<Hittable> m_bvh;
};

} // namespace scene
