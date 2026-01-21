#include "render/renderer.hpp"

#include <algorithm>
#include <cmath>
#include <cstddef>
#include <atomic>
#include <iostream>
#include <limits>
#include <memory>
#include <random>
#include <stdexcept>
#include <thread>
#include <vector>

#include "core/color.hpp"
#include "core/ray.hpp"
#include "core/vec3.hpp"
#include "material/material.hpp"
#include "scene/hittable.hpp"

namespace {

class RandomGenerator {
public:
    RandomGenerator()
        : m_engine(std::random_device{}()),
          m_distribution(0.0, 1.0) {}

    double next() {
        return m_distribution(m_engine);
    }

    static RandomGenerator thread_local_instance() {
        thread_local RandomGenerator rng;
        return rng;
    }

private:
    std::mt19937 m_engine;
    std::uniform_real_distribution<double> m_distribution;
};

core::Color ray_color(const core::Ray& r,
                      const scene::Hittable& world,
                      int depth) {
    if (depth <= 0) {
        return core::Color(0.0, 0.0, 0.0);
    }

    scene::HitRecord record;
    if (world.hit(r, 0.001, std::numeric_limits<double>::infinity(), record)) {
        core::Ray scattered;
        core::Color attenuation;
        const core::Color emitted = record.mat ? record.mat->emitted(record.u, record.v, record.point)
                                               : core::Color(0.0, 0.0, 0.0);
        if (record.mat && record.mat->scatter(r, record, attenuation, scattered)) {
            return emitted + core::hadamard(attenuation, ray_color(scattered, world, depth - 1));
        }
        return emitted;
    }

    const core::Vec3 unit_direction = core::normalize(r.direction());
    const double t = 0.5 * (unit_direction.y + 1.0);
    return (1.0 - t) * core::Color(1.0, 1.0, 1.0) + t * core::Color(0.5, 0.7, 1.0);
}

} // namespace

namespace render {

void render_to_ppm(const scene::Hittable& world,
                   const Camera& camera,
                   const RenderSettings& settings,
                   std::ostream& out) {
    const int image_height = static_cast<int>(settings.image_width / settings.aspect_ratio);
    if (image_height <= 0) {
        throw std::runtime_error("Invalid image dimensions");
    }

    out << "P3\n" << settings.image_width << ' ' << image_height << "\n255\n";

    const int pixel_count = settings.image_width * image_height;
    std::vector<core::Color> framebuffer(pixel_count, core::Color(0.0, 0.0, 0.0));

    const unsigned int hw_threads = std::thread::hardware_concurrency();
    const unsigned int thread_count = settings.thread_count > 0 ? settings.thread_count
                                    : (hw_threads == 0 ? 4u : hw_threads);

    std::atomic<int> next_row{0};

    auto worker = [&](int) {
        RandomGenerator rng = RandomGenerator::thread_local_instance();
        while (true) {
            int j = next_row.fetch_add(1);
            if (j >= image_height) {
                break;
            }
            for (int i = 0; i < settings.image_width; ++i) {
                core::Color pixel_color(0.0, 0.0, 0.0);
                for (int s = 0; s < settings.samples_per_pixel; ++s) {
                    const double u = (static_cast<double>(i) + rng.next()) / (settings.image_width - 1);
                    const double v = (static_cast<double>(j) + rng.next()) / (image_height - 1);
                    const core::Ray r = camera.get_ray(u, v);
                    pixel_color += ray_color(r, world, settings.max_depth);
                }
                const double scale = 1.0 / static_cast<double>(settings.samples_per_pixel);
                core::Color averaged = pixel_color * scale;
                framebuffer[j * settings.image_width + i] = averaged;
            }
        }
    };

    std::vector<std::thread> threads;
    threads.reserve(thread_count);
    for (unsigned int t = 0; t < thread_count; ++t) {
        threads.emplace_back(worker, static_cast<int>(t));
    }
    for (auto& th : threads) {
        th.join();
    }

    for (int j = image_height - 1; j >= 0; --j) {
        std::cerr << "Scanlines remaining: " << j << '\r' << std::flush;
        for (int i = 0; i < settings.image_width; ++i) {
            core::Color averaged = framebuffer[j * settings.image_width + i];
            averaged = core::linear_to_gamma(averaged, 2.0);
            averaged = core::clamp_color(averaged, 0.0, 0.999);
            const int ir = static_cast<int>(255.999 * averaged.x);
            const int ig = static_cast<int>(255.999 * averaged.y);
            const int ib = static_cast<int>(255.999 * averaged.z);
            out << ir << ' ' << ig << ' ' << ib << '\n';
        }
    }

    std::cerr << "\nDone.\n";
}

} // namespace render
