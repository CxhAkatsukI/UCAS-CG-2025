#pragma once

#include <algorithm>
#include <memory>
#include <random>
#include <stdexcept>
#include <vector>

#include "scene/aabb.hpp"
#include "scene/hittable.hpp"

namespace scene {

class BVHNode : public Hittable {
public:
    BVHNode() = default;

    BVHNode(std::vector<std::shared_ptr<Hittable>>& objects, size_t start, size_t end) {
        auto axis = random_axis();
        auto comparator = (axis == 0) ? box_x_compare
                         : (axis == 1) ? box_y_compare
                                       : box_z_compare;

        const size_t object_span = end - start;
        if (object_span == 1) {
            m_left = m_right = objects[start];
        } else if (object_span == 2) {
            if (comparator(objects[start], objects[start + 1])) {
                m_left = objects[start];
                m_right = objects[start + 1];
            } else {
                m_left = objects[start + 1];
                m_right = objects[start];
            }
        } else {
            std::sort(objects.begin() + start, objects.begin() + end, comparator);
            const size_t mid = start + object_span / 2;
            m_left = std::make_shared<BVHNode>(objects, start, mid);
            m_right = std::make_shared<BVHNode>(objects, mid, end);
        }

        AABB box_left, box_right;
        if (!m_left->bounding_box(0, 0, box_left) || !m_right->bounding_box(0, 0, box_right)) {
            throw std::runtime_error("No bounding box in BVHNode constructor.");
        }
        m_box = surrounding_box(box_left, box_right);
    }

    bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const override {
        if (!m_box.hit(r, t_min, t_max)) {
            return false;
        }

        bool hit_left = m_left->hit(r, t_min, t_max, record);
        bool hit_right = m_right->hit(r, t_min, hit_left ? record.t : t_max, record);
        return hit_left || hit_right;
    }

    bool bounding_box(double /*time0*/, double /*time1*/, AABB& output_box) const override {
        output_box = m_box;
        return true;
    }

private:
    static int random_axis() {
        static thread_local std::mt19937 engine(std::random_device{}());
        static thread_local std::uniform_int_distribution<int> dist(0, 2);
        return dist(engine);
    }

    static bool box_compare(const std::shared_ptr<Hittable>& a,
                            const std::shared_ptr<Hittable>& b,
                            int axis) {
        AABB box_a;
        AABB box_b;

        if (!a->bounding_box(0, 0, box_a) || !b->bounding_box(0, 0, box_b)) {
            throw std::runtime_error("No bounding box in BVHNode::box_compare.");
        }

        return box_a.min()[axis] < box_b.min()[axis];
    }

    static bool box_x_compare(const std::shared_ptr<Hittable>& a,
                              const std::shared_ptr<Hittable>& b) {
        return box_compare(a, b, 0);
    }

    static bool box_y_compare(const std::shared_ptr<Hittable>& a,
                              const std::shared_ptr<Hittable>& b) {
        return box_compare(a, b, 1);
    }

    static bool box_z_compare(const std::shared_ptr<Hittable>& a,
                              const std::shared_ptr<Hittable>& b) {
        return box_compare(a, b, 2);
    }

    std::shared_ptr<Hittable> m_left;
    std::shared_ptr<Hittable> m_right;
    AABB m_box;
};

} // namespace scene
