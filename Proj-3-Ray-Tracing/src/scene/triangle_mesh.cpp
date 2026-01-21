#include "scene/triangle_mesh.hpp"

#include <fstream>
#include <sstream>
#include <string>

#include "scene/hittable.hpp"

namespace scene {

TriangleMesh::TriangleMesh(std::vector<std::shared_ptr<Triangle>> triangles)
    : m_triangles(std::move(triangles)) {
    build_bvh();
}

std::shared_ptr<TriangleMesh> TriangleMesh::from_obj(const std::string& path,
                                                     std::shared_ptr<const material::Material> mat,
                                                     double scale,
                                                     const core::Vec3& offset) {
    std::ifstream in(path);
    if (!in) {
        throw std::runtime_error("Failed to open OBJ: " + path);
    }

    std::vector<core::Vec3> positions;
    std::vector<std::shared_ptr<Triangle>> tris;

    std::string line;
    while (std::getline(in, line)) {
        if (line.size() < 2) continue;
        std::istringstream iss(line);
        char tag;
        iss >> tag;
        if (tag == 'v') {
            double x, y, z;
            iss >> x >> y >> z;
            positions.emplace_back(x * scale + offset.x, y * scale + offset.y, z * scale + offset.z);
        } else if (tag == 'f') {
            std::string a, b, c;
            iss >> a >> b >> c;
            if (a.empty() || b.empty() || c.empty()) continue;
            auto parse_index = [](const std::string& token) {
                std::istringstream t(token);
                std::string idx;
                std::getline(t, idx, '/');
                return static_cast<int>(std::stoi(idx)) - 1; // OBJ is 1-based
            };
            const int ia = parse_index(a);
            const int ib = parse_index(b);
            const int ic = parse_index(c);
            if (ia < 0 || ib < 0 || ic < 0 || ia >= static_cast<int>(positions.size()) ||
                ib >= static_cast<int>(positions.size()) || ic >= static_cast<int>(positions.size())) {
                continue;
            }
            tris.push_back(std::make_shared<Triangle>(positions[ia], positions[ib], positions[ic], mat));
        }
    }

    if (tris.empty()) {
        throw std::runtime_error("OBJ contains no triangles: " + path);
    }

    return std::make_shared<TriangleMesh>(std::move(tris));
}

std::shared_ptr<TriangleMesh> TriangleMesh::make_box(const core::Vec3& min,
                                                     const core::Vec3& max,
                                                     std::shared_ptr<const material::Material> mat) {
    const core::Vec3 p000(min.x, min.y, min.z);
    const core::Vec3 p001(min.x, min.y, max.z);
    const core::Vec3 p010(min.x, max.y, min.z);
    const core::Vec3 p011(min.x, max.y, max.z);
    const core::Vec3 p100(max.x, min.y, min.z);
    const core::Vec3 p101(max.x, min.y, max.z);
    const core::Vec3 p110(max.x, max.y, min.z);
    const core::Vec3 p111(max.x, max.y, max.z);

    std::vector<std::shared_ptr<Triangle>> tris;
    tris.reserve(12);

    auto quad = [&](const core::Vec3& a, const core::Vec3& b, const core::Vec3& c, const core::Vec3& d) {
        tris.push_back(std::make_shared<Triangle>(a, b, c, mat));
        tris.push_back(std::make_shared<Triangle>(a, c, d, mat));
    };

    // +X
    quad(p100, p110, p111, p101);
    // -X
    quad(p000, p001, p011, p010);
    // +Y
    quad(p010, p011, p111, p110);
    // -Y
    quad(p000, p100, p101, p001);
    // +Z
    quad(p001, p101, p111, p011);
    // -Z
    quad(p000, p010, p110, p100);

    return std::make_shared<TriangleMesh>(std::move(tris));
}

bool TriangleMesh::hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const {
    return m_bvh ? m_bvh->hit(r, t_min, t_max, record) : false;
}

bool TriangleMesh::bounding_box(double time0, double time1, AABB& output_box) const {
    return m_bvh ? m_bvh->bounding_box(time0, time1, output_box) : false;
}

void TriangleMesh::build_bvh() {
    std::vector<std::shared_ptr<Hittable>> nodes;
    nodes.reserve(m_triangles.size());
    for (auto& t : m_triangles) {
        nodes.push_back(t);
    }
    if (!nodes.empty()) {
        m_bvh = std::make_shared<BVHNode>(nodes, 0, nodes.size());
    }
}

} // namespace scene
