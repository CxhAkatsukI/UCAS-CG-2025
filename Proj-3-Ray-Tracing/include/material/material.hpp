#pragma once

#include <algorithm>
#include <memory>

#include "core/ray.hpp"
#include "core/color.hpp"
#include "material/texture.hpp"
#include "scene/hittable.hpp"

namespace material {

class Material {
public:
    virtual ~Material() = default;
    virtual bool scatter(const core::Ray& r_in,
                         const scene::HitRecord& record,
                         core::Color& attenuation,
                         core::Ray& scattered) const = 0;

    virtual core::Color emitted(double /*u*/, double /*v*/, const core::Vec3& /*point*/) const {
        return core::Color(0.0, 0.0, 0.0);
    }
};

class Lambertian : public Material {
public:
    explicit Lambertian(const core::Color& albedo)
        : m_albedo(std::make_shared<texture::SolidColor>(albedo)) {}

    explicit Lambertian(std::shared_ptr<const texture::Texture> albedo)
        : m_albedo(std::move(albedo)) {}

    bool scatter(const core::Ray& /*r_in*/,
                 const scene::HitRecord& record,
                 core::Color& attenuation,
                 core::Ray& scattered) const override;

private:
    std::shared_ptr<const texture::Texture> m_albedo;
};

class Metal : public Material {
public:
    Metal(const core::Color& albedo, double fuzz = 0.0)
        : m_albedo(albedo), m_fuzz(fuzz < 1 ? fuzz : 1) {}

    bool scatter(const core::Ray& r_in,
                 const scene::HitRecord& record,
                 core::Color& attenuation,
                 core::Ray& scattered) const override;

private:
    core::Color m_albedo;
    double m_fuzz;
};

class Dielectric : public Material {
public:
    explicit Dielectric(double index_of_refraction)
        : m_ir(index_of_refraction) {}

    bool scatter(const core::Ray& r_in,
                 const scene::HitRecord& record,
                 core::Color& attenuation,
                 core::Ray& scattered) const override;

private:
    static double reflectance(double cosine, double ref_idx);

    double m_ir; // index of refraction
};

class DiffuseLight : public Material {
public:
    explicit DiffuseLight(const core::Color& emit)
        : m_emit(emit) {}

    bool scatter(const core::Ray& /*r_in*/, const scene::HitRecord& /*record*/, core::Color& /*attenuation*/, core::Ray& /*scattered*/) const override {
        return false;
    }

    core::Color emitted(double /*u*/, double /*v*/, const core::Vec3& /*point*/) const override {
        return m_emit;
    }

private:
    core::Color m_emit;
};

class Glossy : public Material {
public:
    Glossy(const core::Color& diffuse,
           const core::Color& specular,
           double roughness = 0.2,
           double specular_chance = 0.5)
        : m_diffuse(diffuse),
          m_specular(specular),
          m_roughness(std::clamp(roughness, 0.0, 1.0)),
          m_specular_chance(std::clamp(specular_chance, 0.0, 1.0)) {}

    bool scatter(const core::Ray& r_in,
                 const scene::HitRecord& record,
                 core::Color& attenuation,
                 core::Ray& scattered) const override;

private:
    core::Color m_diffuse;
    core::Color m_specular;
    double m_roughness;
    double m_specular_chance;
};

} // namespace material
