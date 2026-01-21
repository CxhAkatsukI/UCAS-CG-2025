#pragma once

#include <cmath>
#include <memory>

#include "core/color.hpp"
#include "core/vec3.hpp"

namespace texture {

class Texture {
public:
    virtual ~Texture() = default;
    virtual core::Color value(double u, double v, const core::Vec3& point) const = 0;
};

class SolidColor : public Texture {
public:
    SolidColor() : m_color(0.0, 0.0, 0.0) {}
    explicit SolidColor(const core::Color& color) : m_color(color) {}

    core::Color value(double, double, const core::Vec3&) const override {
        return m_color;
    }

private:
    core::Color m_color;
};

class CheckerTexture : public Texture {
public:
    CheckerTexture(const core::Color& even, const core::Color& odd, double scale = 5.0)
        : m_even(std::make_shared<SolidColor>(even)),
          m_odd(std::make_shared<SolidColor>(odd)),
          m_scale(scale) {}

    CheckerTexture(std::shared_ptr<const Texture> even,
                   std::shared_ptr<const Texture> odd,
                   double scale = 5.0)
        : m_even(std::move(even)), m_odd(std::move(odd)), m_scale(scale) {}

    core::Color value(double u, double v, const core::Vec3& point) const override {
        const double sines = std::sin(m_scale * point.x) *
                             std::sin(m_scale * point.y) *
                             std::sin(m_scale * point.z);
        if (sines < 0.0) {
            return m_odd->value(u, v, point);
        }
        return m_even->value(u, v, point);
    }

private:
    std::shared_ptr<const Texture> m_even;
    std::shared_ptr<const Texture> m_odd;
    double m_scale;
};

} // namespace texture
