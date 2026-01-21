#pragma once

#include <memory>
#include <vector>

#include "scene/hittable.hpp"

namespace scene {

class HittableList : public Hittable {
public:
    HittableList() = default;

    void clear() { m_objects.clear(); }

    void add(std::shared_ptr<Hittable> object) {
        m_objects.push_back(std::move(object));
    }

    bool hit(const core::Ray& r, double t_min, double t_max, HitRecord& record) const override {
        HitRecord temp_record;
        bool hit_anything = false;
        double closest_so_far = t_max;

        for (const auto& object : m_objects) {
            if (object->hit(r, t_min, closest_so_far, temp_record)) {
                hit_anything = true;
                closest_so_far = temp_record.t;
                record = temp_record;
            }
        }

        return hit_anything;
    }

    bool bounding_box(double time0, double time1, AABB& output_box) const override {
        if (m_objects.empty()) {
            return false;
        }

        AABB temp_box;
        bool first_box = true;

        for (const auto& object : m_objects) {
            if (!object->bounding_box(time0, time1, temp_box)) {
                return false;
            }
            output_box = first_box ? temp_box : surrounding_box(output_box, temp_box);
            first_box = false;
        }

        return true;
    }

private:
    std::vector<std::shared_ptr<Hittable>> m_objects;
};

} // namespace scene
