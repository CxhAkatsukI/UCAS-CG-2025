#include "material/material.hpp"

#include <cmath>
#include <random>

namespace {

double random_double(double min = 0.0, double max = 1.0) {
    static thread_local std::mt19937 engine(std::random_device{}());
    static thread_local std::uniform_real_distribution<double> dist(0.0, 1.0);
    return min + (max - min) * dist(engine);
}

core::Vec3 random_in_unit_sphere() {
    while (true) {
        const core::Vec3 p(random_double(-1.0, 1.0),
                           random_double(-1.0, 1.0),
                           random_double(-1.0, 1.0));
        if (p.length_squared() >= 1.0) {
            continue;
        }
        return p;
    }
}

core::Vec3 random_unit_vector() {
    return core::normalize(random_in_unit_sphere());
}

core::Vec3 refract(const core::Vec3& uv, const core::Vec3& n, double etai_over_etat) {
    const double cos_theta = std::fmin(core::dot(-uv, n), 1.0);
    const core::Vec3 r_out_perp = etai_over_etat * (uv + cos_theta * n);
    const core::Vec3 r_out_parallel = -std::sqrt(std::fabs(1.0 - r_out_perp.length_squared())) * n;
    return r_out_perp + r_out_parallel;
}

} // namespace

namespace material {

bool Lambertian::scatter(const core::Ray& /*r_in*/,
                         const scene::HitRecord& record,
                         core::Color& attenuation,
                         core::Ray& scattered) const {
    core::Vec3 scatter_direction = record.normal + random_unit_vector();
    if (scatter_direction.length_squared() < 1e-8) {
        scatter_direction = record.normal;
    }
    scattered = core::Ray(record.point, scatter_direction);
    attenuation = m_albedo->value(record.u, record.v, record.point);
    return true;
}

bool Metal::scatter(const core::Ray& r_in,
                    const scene::HitRecord& record,
                    core::Color& attenuation,
                    core::Ray& scattered) const {
    const core::Vec3 reflected = core::reflect(core::normalize(r_in.direction()), record.normal);
    scattered = core::Ray(record.point, reflected + m_fuzz * random_in_unit_sphere());
    attenuation = m_albedo;
    return core::dot(scattered.direction(), record.normal) > 0;
}

bool Dielectric::scatter(const core::Ray& r_in,
                         const scene::HitRecord& record,
                         core::Color& attenuation,
                         core::Ray& scattered) const {
    attenuation = core::Color(1.0, 1.0, 1.0);
    const double refraction_ratio = record.front_face ? (1.0 / m_ir) : m_ir;

    const core::Vec3 unit_direction = core::normalize(r_in.direction());
    const double cos_theta = std::fmin(core::dot(-unit_direction, record.normal), 1.0);
    const double sin_theta = std::sqrt(1.0 - cos_theta * cos_theta);

    bool cannot_refract = refraction_ratio * sin_theta > 1.0;
    core::Vec3 direction;

    if (cannot_refract || reflectance(cos_theta, refraction_ratio) > random_double()) {
        direction = core::reflect(unit_direction, record.normal);
    } else {
        direction = refract(unit_direction, record.normal, refraction_ratio);
    }

    scattered = core::Ray(record.point, direction);
    return true;
}

double Dielectric::reflectance(double cosine, double ref_idx) {
    double r0 = (1 - ref_idx) / (1 + ref_idx);
    r0 = r0 * r0;
    return r0 + (1 - r0) * std::pow((1 - cosine), 5);
}

bool Glossy::scatter(const core::Ray& r_in,
                     const scene::HitRecord& record,
                     core::Color& attenuation,
                     core::Ray& scattered) const {
    const double choose_specular = random_double();
    if (choose_specular < m_specular_chance) {
        core::Vec3 reflected = core::reflect(core::normalize(r_in.direction()), record.normal);
        reflected = core::normalize(reflected + m_roughness * random_in_unit_sphere());
        scattered = core::Ray(record.point, reflected);
        attenuation = m_specular;
        return core::dot(scattered.direction(), record.normal) > 0;
    }

    core::Vec3 scatter_direction = record.normal + random_unit_vector();
    if (scatter_direction.length_squared() < 1e-8) {
        scatter_direction = record.normal;
    }
    scattered = core::Ray(record.point, scatter_direction);
    attenuation = m_diffuse;
    return true;
}

} // namespace material
