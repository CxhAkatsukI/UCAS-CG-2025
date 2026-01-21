#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <iostream>
#include <memory>
#include <stdexcept>
#include <string>
#include <vector>

#include "core/vec3.hpp"
#include "render/camera.hpp"
#include "render/renderer.hpp"
#include "scene/bvh.hpp"
#include "scene/sphere.hpp"
#include "scene/triangle_mesh.hpp"
#include "material/material.hpp"
#include "material/texture.hpp"

namespace {

struct CliOptions {
    bool animation = false;
    int frame = 0;
    int total_frames = 1;
    std::filesystem::path output_path;
};

std::string require_value(const char* name, int& index, int argc, char** argv) {
    if (index + 1 >= argc) {
        throw std::runtime_error(std::string("Missing value for ") + name);
    }
    return std::string(argv[++index]);
}

CliOptions parse_cli(int argc, char** argv) {
    CliOptions opts;
    for (int i = 1; i < argc; ++i) {
        const std::string arg(argv[i]);
        if (arg == "--frame") {
            opts.frame = std::stoi(require_value("--frame", i, argc, argv));
            if (opts.frame < 0) {
                opts.frame = 0;
            }
            opts.animation = true;
        } else if (arg == "--frames") {
            opts.total_frames = std::stoi(require_value("--frames", i, argc, argv));
            if (opts.total_frames < 1) {
                opts.total_frames = 1;
            }
        } else if (arg == "--output") {
            opts.output_path = require_value("--output", i, argc, argv);
        } else if (arg.rfind("--output=", 0) == 0) {
            opts.output_path = arg.substr(std::string("--output=").size());
        } else {
            throw std::runtime_error("Unknown argument: " + arg);
        }
    }

    if (opts.total_frames > 1) {
        opts.animation = true;
    }

    return opts;
}

struct AnimationState {
    double t = 0.0;
    int frame_index = 0;
    int total_frames = 1;
};

AnimationState compute_animation_state(const CliOptions& opts) {
    AnimationState state;
    state.total_frames = std::max(1, opts.total_frames);
    if (state.total_frames == 1) {
        state.frame_index = 0;
        state.t = 0.0;
        return state;
    }

    state.frame_index = opts.frame % state.total_frames;
    state.t = static_cast<double>(state.frame_index) /
              static_cast<double>(state.total_frames - 1);
    return state;
}

} // namespace

int main(int argc, char** argv) {
    CliOptions cli_opts;
    try {
        cli_opts = parse_cli(argc, argv);
    } catch (const std::exception& e) {
        std::cerr << "Argument error: " << e.what() << "\n";
        return 1;
    }

    const AnimationState anim_state = cli_opts.animation
        ? compute_animation_state(cli_opts)
        : AnimationState{};
    const double angle = anim_state.t * 2.0 * 3.1415926535897932385;

    if (cli_opts.animation) {
        std::cout << "Rendering frame " << (anim_state.frame_index + 1)
                  << '/' << anim_state.total_frames
                  << " (t=" << anim_state.t << ")" << std::endl;
    }

    const core::Vec3 center_position(0.3 * std::sin(angle),
                                     0.05 * std::sin(2.0 * angle),
                                     -1.0 + 0.2 * std::sin(angle));
    const core::Vec3 warm_light_position(2.0 + 0.7 * std::sin(angle),
                                         3.0 + 0.4 * std::sin(1.5 * angle),
                                         0.3 * std::sin(0.5 * angle));
    const double warm_light_radius = 0.6 + 0.1 * std::sin(2.0 * angle);
    const double warm_light_pulse = 1.0 + 0.2 * std::sin(2.0 * angle);

    auto checker_tex = std::make_shared<texture::CheckerTexture>(core::Color(0.2, 0.3, 0.1), core::Color(0.9, 0.9, 0.9), 3.0);
    auto ground_material = std::make_shared<material::Lambertian>(checker_tex);
    auto center_material = std::make_shared<material::Glossy>(core::Color(0.2, 0.3, 0.8), core::Color(0.9, 0.9, 1.0), 0.1, 0.7);
    auto left_material = std::make_shared<material::Dielectric>(1.5);
    auto right_material = std::make_shared<material::Metal>(core::Color(0.8, 0.6, 0.2), 0.1);
    auto light_material = std::make_shared<material::DiffuseLight>(core::Color(3.5, 3.8, 4.2));
    auto warm_light = std::make_shared<material::DiffuseLight>(core::Color(2.8, 1.4, 0.4) * warm_light_pulse);
    auto dusk_fill_light = std::make_shared<material::DiffuseLight>(core::Color(0.25, 0.35, 0.8));
    auto ember_rim_light = std::make_shared<material::DiffuseLight>(core::Color(0.9, 0.45, 0.2));
    auto box_material = std::make_shared<material::Lambertian>(core::Color(0.7, 0.2, 0.2));
    auto arma_material = std::make_shared<material::Lambertian>(core::Color(0.65, 0.65, 0.65));

    std::vector<std::shared_ptr<scene::Hittable>> objects;
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(0.0, -100.5, -1.0), 100.0, ground_material));
    objects.push_back(std::make_shared<scene::Sphere>(center_position, 0.5, center_material));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(-1.0, 0.0, -1.0), 0.5, left_material));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(-1.0, 0.0, -1.0), -0.45, left_material));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(1.0, 0.0, -1.0), 0.5, right_material));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(0.0, 5.5, -1.5), 1.7, light_material));
    objects.push_back(std::make_shared<scene::Sphere>(warm_light_position, warm_light_radius, warm_light));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(6.0, 7.0, 3.0), 4.0, dusk_fill_light));
    objects.push_back(std::make_shared<scene::Sphere>(core::Vec3(-8.0, 4.5, -12.0), 3.0, ember_rim_light));
    objects.push_back(scene::TriangleMesh::make_box(core::Vec3(1.5, -0.5, -1.5), core::Vec3(2.5, 0.5, -0.5), box_material));

    // Import armadillo OBJ from sibling project, scaled and offset into view.
    const std::filesystem::path arma_path = std::filesystem::path("../Proj-2-Mesh-Simplification/assets/armadillo.obj");
    if (std::filesystem::exists(arma_path)) {
        try {
            auto armadillo = scene::TriangleMesh::from_obj(arma_path.string(), arma_material, 1.0, core::Vec3(-1.5, -0.5, -2.5));
            objects.push_back(armadillo);
        } catch (const std::exception& e) {
            std::cerr << "Failed to load armadillo OBJ: " << e.what() << "\n";
        }
    } else {
        std::cerr << "Armadillo OBJ not found at " << arma_path << "\n";
    }

    auto world = std::make_shared<scene::BVHNode>(objects, 0, objects.size());

    render::RenderSettings settings;
    settings.image_width = 800;
    settings.aspect_ratio = 16.0 / 9.0;
    settings.samples_per_pixel = 1000;
    settings.max_depth = 50;
    settings.thread_count = 0; // auto

    const double orbit_radius = 1.5;
    const core::Vec3 look_from(3.0 + orbit_radius * (std::cos(angle) - 1.0),
                               2.3 + 0.4 * std::sin(0.5 * angle),
                               3.2 + orbit_radius * std::sin(angle));
    const core::Vec3 look_at(center_position.x,
                             center_position.y + 0.15,
                             center_position.z - 0.2);
    const core::Vec3 vup(0.0, 1.0, 0.0);
    const double focus_dist = (look_from - look_at).length();
    const double aperture = 0.15;
    render::Camera camera(look_from, look_at, vup, 20.0, settings.aspect_ratio, aperture, focus_dist);

    std::filesystem::path output_path = cli_opts.output_path.empty()
        ? std::filesystem::path("output") / "basic.ppm"
        : cli_opts.output_path;
    if (output_path.has_parent_path()) {
        std::filesystem::create_directories(output_path.parent_path());
    }
    std::ofstream out_file(output_path);
    if (!out_file) {
        std::cerr << "Failed to open output file: " << output_path << '\n';
        return 1;
    }

    render::render_to_ppm(*world, camera, settings, out_file);
    std::cout << "Rendered image saved to " << output_path << "\n";
    return 0;
}
