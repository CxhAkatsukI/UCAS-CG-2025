#include <cuda_runtime.h>

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <memory>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#define CUDA_CHECK(expr)                                                                        \
    do {                                                                                       \
        cudaError_t err = (expr);                                                              \
        if (err != cudaSuccess) {                                                              \
            fprintf(stderr, "CUDA error %s at %s:%d\n", cudaGetErrorString(err), __FILE__, __LINE__); \
            std::exit(EXIT_FAILURE);                                                           \
        }                                                                                      \
    } while (0)

struct CliOptions {
    bool animation = false;
    int frame = 0;
    int total_frames = 1;
    std::string output_path;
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

// Minimal math utilities
struct Vec3 {
    double x, y, z;
    __host__ __device__ Vec3() : x(0), y(0), z(0) {}
    __host__ __device__ Vec3(double xx, double yy, double zz) : x(xx), y(yy), z(zz) {}
    __host__ __device__ Vec3 operator-() const { return Vec3(-x, -y, -z); }
    __host__ __device__ Vec3& operator+=(const Vec3& v) {
        x += v.x; y += v.y; z += v.z; return *this; }
    __host__ __device__ Vec3& operator*=(double s) { x *= s; y *= s; z *= s; return *this; }
    __host__ __device__ Vec3& operator/=(double s) { return *this *= (1.0 / s); }
    __host__ __device__ double operator[](int i) const { return i == 0 ? x : (i == 1 ? y : z); }
    __host__ __device__ double& operator[](int i) { return i == 0 ? x : (i == 1 ? y : z); }
    __host__ __device__ double length_squared() const { return x*x + y*y + z*z; }
    __host__ __device__ double length() const { return sqrt(length_squared()); }
};
__host__ __device__ inline Vec3 operator+(Vec3 a, const Vec3& b) { a += b; return a; }
__host__ __device__ inline Vec3 operator-(Vec3 a, const Vec3& b) { a.x -= b.x; a.y -= b.y; a.z -= b.z; return a; }
__host__ __device__ inline Vec3 operator*(Vec3 a, double s) { a *= s; return a; }
__host__ __device__ inline Vec3 operator*(double s, Vec3 a) { return a * s; }
__host__ __device__ inline Vec3 operator/(Vec3 a, double s) { a /= s; return a; }
__host__ __device__ inline double dot(const Vec3& a, const Vec3& b) { return a.x*b.x + a.y*b.y + a.z*b.z; }
__host__ __device__ inline Vec3 cross(const Vec3& a, const Vec3& b) {
    return Vec3(a.y*b.z - a.z*b.y,
                a.z*b.x - a.x*b.z,
                a.x*b.y - a.y*b.x);
}
__host__ __device__ inline Vec3 normalize(const Vec3& v) { double len = v.length(); return len > 0 ? v / len : Vec3(); }
__host__ __device__ inline Vec3 hadamard(const Vec3& a, const Vec3& b) { return Vec3(a.x*b.x, a.y*b.y, a.z*b.z); }
__host__ __device__ inline Vec3 reflect(const Vec3& v, const Vec3& n) { return v - 2.0 * dot(v, n) * n; }

struct Ray {
    Vec3 origin;
    Vec3 direction;
    __host__ __device__ Ray() {}
    __host__ __device__ Ray(const Vec3& o, const Vec3& d) : origin(o), direction(d) {}
    __host__ __device__ Vec3 at(double t) const { return origin + direction * t; }
};

// Simple RNG per thread (LCG)
__device__ inline unsigned int lcg_next(unsigned int x) {
    return x * 1664525u + 1013904223u;
}
__device__ inline double rand01(unsigned int& state) {
    state = lcg_next(state);
    return (state & 0x00FFFFFF) / static_cast<double>(0x01000000);
}
__device__ Vec3 random_in_unit_sphere(unsigned int& state) {
    while (true) {
        Vec3 p(rand01(state) * 2.0 - 1.0, rand01(state) * 2.0 - 1.0, rand01(state) * 2.0 - 1.0);
        if (p.length_squared() >= 1.0) continue;
        return p;
    }
}
__device__ Vec3 random_unit_vector(unsigned int& state) {
    return normalize(random_in_unit_sphere(state));
}

__device__ Vec3 random_in_unit_disk(unsigned int& state) {
    while (true) {
        Vec3 p(rand01(state) * 2.0 - 1.0, rand01(state) * 2.0 - 1.0, 0.0);
        if (p.length_squared() >= 1.0) continue;
        return p;
    }
}

enum MaterialType { MAT_LAMBERTIAN, MAT_METAL, MAT_DIELECTRIC, MAT_EMISSIVE, MAT_CHECKER, MAT_GLOSSY };

struct Material {
    MaterialType type;
    Vec3 albedo;
    Vec3 aux;    // secondary color (checker second color or glossy specular)
    double fuzz; // metal roughness / glossy roughness
    double ir;   // index of refraction for dielectric
    double mix;  // glossy specular weight or checker frequency
};

struct HitRecord {
    Vec3 p;
    Vec3 normal;
    double t;
    bool front_face;
    int material_idx;
};

struct Sphere {
    Vec3 center;
    double radius;
    int material_idx;
    __device__ bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const {
        Vec3 oc = r.origin - center;
        double a = r.direction.length_squared();
        double half_b = dot(oc, r.direction);
        double c = oc.length_squared() - radius * radius;
        double discriminant = half_b * half_b - a * c;
        if (discriminant < 0.0) return false;
        double sqrt_disc = sqrt(discriminant);
        double root = (-half_b - sqrt_disc) / a;
        if (root < t_min || root > t_max) {
            root = (-half_b + sqrt_disc) / a;
            if (root < t_min || root > t_max) return false;
        }
        rec.t = root;
        rec.p = r.at(rec.t);
        Vec3 outward = (rec.p - center) / radius;
        rec.front_face = dot(r.direction, outward) < 0;
        rec.normal = rec.front_face ? outward : -outward;
        rec.material_idx = material_idx;
        return true;
    }
};

struct Triangle {
    Vec3 v0;
    Vec3 v1;
    Vec3 v2;
    Vec3 normal;
    int material_idx;

    __device__ bool hit(const Ray& r, double t_min, double t_max, HitRecord& rec) const {
        const Vec3 edge1 = v1 - v0;
        const Vec3 edge2 = v2 - v0;
        const Vec3 pvec = cross(r.direction, edge2);
        const double det = dot(edge1, pvec);
        if (fabs(det) < 1e-10) return false;
        const double inv_det = 1.0 / det;
        const Vec3 tvec = r.origin - v0;
        const double u = dot(tvec, pvec) * inv_det;
        if (u < 0.0 || u > 1.0) return false;
        const Vec3 qvec = cross(tvec, edge1);
        const double v = dot(r.direction, qvec) * inv_det;
        if (v < 0.0 || u + v > 1.0) return false;
        const double t = dot(edge2, qvec) * inv_det;
        if (t < t_min || t > t_max) return false;

        rec.t = t;
        rec.p = r.at(t);
        rec.front_face = dot(r.direction, normal) < 0;
        rec.normal = rec.front_face ? normal : -normal;
        rec.material_idx = material_idx;
        return true;
    }
};

struct AABB {
    Vec3 min;
    Vec3 max;
    __host__ __device__ AABB() : min(0,0,0), max(0,0,0) {}
    __host__ __device__ AABB(const Vec3& a, const Vec3& b) : min(a), max(b) {}
    __host__ __device__ bool hit(const Ray& r, double t_min, double t_max) const {
        for (int a = 0; a < 3; ++a) {
            const double inv_d = 1.0 / r.direction[a];
            double t0 = (min[a] - r.origin[a]) * inv_d;
            double t1 = (max[a] - r.origin[a]) * inv_d;
            if (inv_d < 0.0) {
                double tmp = t0; t0 = t1; t1 = tmp;
            }
            t_min = t0 > t_min ? t0 : t_min;
            t_max = t1 < t_max ? t1 : t_max;
            if (t_max <= t_min) return false;
        }
        return true;
    }
};

__host__ __device__ inline AABB surrounding_box(const AABB& a, const AABB& b) {
    Vec3 small(fmin(a.min.x, b.min.x), fmin(a.min.y, b.min.y), fmin(a.min.z, b.min.z));
    Vec3 big  (fmax(a.max.x, b.max.x), fmax(a.max.y, b.max.y), fmax(a.max.z, b.max.z));
    return AABB(small, big);
}

struct BVHNode {
    AABB box;
    int left;
    int right;
    int start;
    int count;
};

static AABB triangle_bounds(const Triangle& t) {
    Vec3 mn(fmin(t.v0.x, fmin(t.v1.x, t.v2.x)),
            fmin(t.v0.y, fmin(t.v1.y, t.v2.y)),
            fmin(t.v0.z, fmin(t.v1.z, t.v2.z)));
    Vec3 mx(fmax(t.v0.x, fmax(t.v1.x, t.v2.x)),
            fmax(t.v0.y, fmax(t.v1.y, t.v2.y)),
            fmax(t.v0.z, fmax(t.v1.z, t.v2.z)));
    return AABB(mn, mx);
}

static Vec3 triangle_centroid(const Triangle& t) {
    return (t.v0 + t.v1 + t.v2) / 3.0;
}

static int build_bvh_recursive(std::vector<Triangle>& tris, std::vector<int>& idx, int start, int end, std::vector<BVHNode>& nodes) {
    const int count = end - start;
    BVHNode node{};

    AABB bounds = triangle_bounds(tris[idx[start]]);
    for (int i = start + 1; i < end; ++i) {
        bounds = surrounding_box(bounds, triangle_bounds(tris[idx[i]]));
    }

    node.box = bounds;

    if (count <= 4) {
        node.start = start;
        node.count = count;
        node.left = -1;
        node.right = -1;
        int node_index = static_cast<int>(nodes.size());
        nodes.push_back(node);
        return node_index;
    }

    AABB centroid_box(triangle_centroid(tris[idx[start]]), triangle_centroid(tris[idx[start]]));
    for (int i = start + 1; i < end; ++i) {
        const Vec3 c = triangle_centroid(tris[idx[i]]);
        centroid_box.min.x = fmin(centroid_box.min.x, c.x);
        centroid_box.min.y = fmin(centroid_box.min.y, c.y);
        centroid_box.min.z = fmin(centroid_box.min.z, c.z);
        centroid_box.max.x = fmax(centroid_box.max.x, c.x);
        centroid_box.max.y = fmax(centroid_box.max.y, c.y);
        centroid_box.max.z = fmax(centroid_box.max.z, c.z);
    }
    Vec3 extent = centroid_box.max - centroid_box.min;
    int axis = 0;
    if (extent.y > extent.x && extent.y >= extent.z) axis = 1;
    else if (extent.z > extent.x && extent.z >= extent.y) axis = 2;

    auto axis_cmp = [&](int a, int b) {
        return triangle_centroid(tris[a])[axis] < triangle_centroid(tris[b])[axis];
    };
    int mid = start + count / 2;
    std::nth_element(idx.begin() + start, idx.begin() + mid, idx.begin() + end, axis_cmp);

    int node_index = static_cast<int>(nodes.size());
    nodes.push_back({});
    nodes[node_index].box = bounds;
    nodes[node_index].count = 0;
    nodes[node_index].start = -1;
    nodes[node_index].left = build_bvh_recursive(tris, idx, start, mid, nodes);
    nodes[node_index].right = build_bvh_recursive(tris, idx, mid, end, nodes);
    return node_index;
}

static void build_bvh(std::vector<Triangle>& tris, std::vector<BVHNode>& nodes) {
    if (tris.empty()) return;
    std::vector<int> idx(tris.size());
    for (size_t i = 0; i < idx.size(); ++i) idx[i] = static_cast<int>(i);

    nodes.reserve(tris.size() * 2);
    build_bvh_recursive(tris, idx, 0, static_cast<int>(idx.size()), nodes);

    std::vector<Triangle> reordered(tris.size());
    for (size_t i = 0; i < idx.size(); ++i) {
        reordered[i] = tris[idx[i]];
    }
    tris.swap(reordered);
}

struct Camera {
    Vec3 origin;
    Vec3 lower_left_corner;
    Vec3 horizontal;
    Vec3 vertical;
    Vec3 u, v, w;
    double lens_radius;

    __host__ Camera(const Vec3& look_from, const Vec3& look_at, const Vec3& vup, double vfov, double aspect_ratio, double aperture, double focus_dist) {
        double theta = vfov * 3.1415926535897932385 / 180.0;
        double h = tan(theta / 2.0);
        double viewport_height = 2.0 * h;
        double viewport_width = aspect_ratio * viewport_height;
        w = normalize(look_from - look_at);
        u = normalize(cross(vup, w));
        v = cross(w, u);
        origin = look_from;
        horizontal = focus_dist * viewport_width * u;
        vertical = focus_dist * viewport_height * v;
        lower_left_corner = origin - horizontal / 2.0 - vertical / 2.0 - focus_dist * w;
        lens_radius = aperture * 0.5;
    }

    __device__ Ray get_ray(double s, double t, unsigned int& state) const {
        Vec3 rd = lens_radius * random_in_unit_disk(state);
        Vec3 offset = u * rd.x + v * rd.y;
        return Ray(origin + offset, lower_left_corner + s * horizontal + t * vertical - origin - offset);
    }
};

__device__ Vec3 refract(const Vec3& uv, const Vec3& n, double etai_over_etat) {
    double cos_theta = fmin(dot(-uv, n), 1.0);
    Vec3 r_out_perp = etai_over_etat * (uv + cos_theta * n);
    Vec3 r_out_parallel = -sqrt(fabs(1.0 - r_out_perp.length_squared())) * n;
    return r_out_perp + r_out_parallel;
}

__device__ double reflectance(double cosine, double ref_idx) {
    double r0 = (1 - ref_idx) / (1 + ref_idx);
    r0 = r0 * r0;
    return r0 + (1 - r0) * pow((1 - cosine), 5);
}

__device__ Vec3 ray_color(Ray r,
                          const Sphere* spheres,
                          int sphere_count,
                          const Triangle* tris,
                          int tri_count,
                          const BVHNode* nodes,
                          int node_count,
                          const Material* materials,
                          int depth,
                          unsigned int& state) {
    Vec3 throughput(1.0, 1.0, 1.0);
    for (int bounce = 0; bounce < depth; ++bounce) {
        double t_min = 0.001;
        double t_max = 1e20;
        HitRecord hit{};
        bool any_hit = false;
        double closest = t_max;
        for (int i = 0; i < sphere_count; ++i) {
            HitRecord temp;
            if (spheres[i].hit(r, t_min, closest, temp)) {
                any_hit = true;
                closest = temp.t;
                hit = temp;
            }
        }

        if (node_count > 0) {
            int stack[64];
            int top = 0;
            stack[top++] = 0;
            while (top > 0) {
                int idx = stack[--top];
                const BVHNode& n = nodes[idx];
                if (!n.box.hit(r, t_min, closest)) continue;
                if (n.count > 0) {
                    for (int i = 0; i < n.count; ++i) {
                        HitRecord temp;
                        if (tris[n.start + i].hit(r, t_min, closest, temp)) {
                            any_hit = true;
                            closest = temp.t;
                            hit = temp;
                        }
                    }
                } else {
                    if (n.left >= 0) stack[top++] = n.left;
                    if (n.right >= 0) stack[top++] = n.right;
                }
            }
        }

        if (!any_hit) {
            Vec3 unit_direction = normalize(r.direction);
            double t = 0.5 * (unit_direction.y + 1.0);
            Vec3 sky = (1.0 - t) * Vec3(1.0, 1.0, 1.0) + t * Vec3(0.5, 0.7, 1.0);
            return hadamard(throughput, sky);
        }

        const Material& mat = materials[hit.material_idx];
        if (mat.type == MAT_EMISSIVE) {
            return hadamard(throughput, mat.albedo);
        }

        Ray scattered;
        Vec3 attenuation;
        if (mat.type == MAT_LAMBERTIAN) {
            Vec3 scatter_dir = hit.normal + random_unit_vector(state);
            if (scatter_dir.length_squared() < 1e-8) scatter_dir = hit.normal;
            scattered = Ray(hit.p, scatter_dir);
            attenuation = mat.albedo;
        } else if (mat.type == MAT_CHECKER) {
            double freq = mat.mix > 0.0 ? mat.mix : 3.0;
            double sines = sin(freq * hit.p.x) * sin(freq * hit.p.y) * sin(freq * hit.p.z);
            Vec3 base = sines < 0 ? mat.albedo : mat.aux;
            Vec3 scatter_dir = hit.normal + random_unit_vector(state);
            if (scatter_dir.length_squared() < 1e-8) scatter_dir = hit.normal;
            scattered = Ray(hit.p, scatter_dir);
            attenuation = base;
        } else if (mat.type == MAT_METAL) {
            Vec3 reflected = reflect(normalize(r.direction), hit.normal);
            scattered = Ray(hit.p, reflected + mat.fuzz * random_in_unit_sphere(state));
            attenuation = mat.albedo;
            if (dot(scattered.direction, hit.normal) <= 0) return Vec3(0, 0, 0);
        } else if (mat.type == MAT_GLOSSY) {
            double spec_chance = mat.mix;
            Vec3 lambert_dir = hit.normal + random_unit_vector(state);
            if (lambert_dir.length_squared() < 1e-8) lambert_dir = hit.normal;
            Vec3 reflected = reflect(normalize(r.direction), hit.normal) + mat.fuzz * random_in_unit_sphere(state);
            bool use_spec = rand01(state) < spec_chance && dot(reflected, hit.normal) > 0;
            scattered = Ray(hit.p, use_spec ? reflected : lambert_dir);
            attenuation = use_spec ? mat.aux : mat.albedo;
            if (use_spec && dot(scattered.direction, hit.normal) <= 0) return Vec3(0, 0, 0);
        } else { // MAT_DIELECTRIC
            attenuation = Vec3(1.0, 1.0, 1.0);
            double refraction_ratio = hit.front_face ? (1.0 / mat.ir) : mat.ir;
            Vec3 unit_direction = normalize(r.direction);
            double cos_theta = fmin(dot(-unit_direction, hit.normal), 1.0);
            double sin_theta = sqrt(fmax(0.0, 1.0 - cos_theta * cos_theta));
            bool cannot_refract = refraction_ratio * sin_theta > 1.0;
            Vec3 direction;
            if (cannot_refract || reflectance(cos_theta, refraction_ratio) > rand01(state)) {
                direction = reflect(unit_direction, hit.normal);
            } else {
                direction = refract(unit_direction, hit.normal, refraction_ratio);
            }
            scattered = Ray(hit.p, direction);
        }

        throughput = hadamard(throughput, attenuation);
        r = scattered;
    }
    return Vec3(0, 0, 0);
}

__global__ void render_kernel(Vec3* fb,
                              int image_width,
                              int image_height,
                              int y_start,
                              int y_end,
                              int samples_per_pixel,
                              int max_depth,
                              const Sphere* spheres,
                              int sphere_count,
                              const Triangle* tris,
                              int tri_count,
                              const BVHNode* nodes,
                              int node_count,
                              const Material* materials,
                              Camera camera) {
    int i = blockIdx.x * blockDim.x + threadIdx.x;
    int j_local = blockIdx.y * blockDim.y + threadIdx.y;
    int j = y_start + j_local;
    if (i >= image_width || j >= y_end) return;
    int pixel_index = j * image_width + i;

    unsigned int rng_state = (pixel_index + 1) * 9781u + 1u;
    Vec3 color(0, 0, 0);
    for (int s = 0; s < samples_per_pixel; ++s) {
        double u = (static_cast<double>(i) + rand01(rng_state)) / (image_width - 1);
        double v = (static_cast<double>(j) + rand01(rng_state)) / (image_height - 1);
        Ray r = camera.get_ray(u, v, rng_state);
        color += ray_color(r, spheres, sphere_count, tris, tri_count, nodes, node_count, materials, max_depth, rng_state);
    }
    color /= static_cast<double>(samples_per_pixel);
    // gamma 2.0
    color.x = sqrt(color.x);
    color.y = sqrt(color.y);
    color.z = sqrt(color.z);
    fb[pixel_index] = color;
}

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
        std::cout << "Rendering CUDA frame " << (anim_state.frame_index + 1)
                  << '/' << anim_state.total_frames
                  << " (t=" << anim_state.t << ")" << std::endl;
    }

    const int image_width = 1920; // increase resolution for best quality
    const double aspect_ratio = 16.0 / 9.0;
    const int image_height = static_cast<int>(image_width / aspect_ratio);
    const int samples_per_pixel = 1000; // higher samples for cleaner image
    const int max_depth = 50; // allow deeper light transport

    const Vec3 center_position(0.3 * std::sin(angle),
                               0.05 * std::sin(2.0 * angle),
                               -1.0 + 0.2 * std::sin(angle));
    const Vec3 warm_light_position(2.0 + 0.7 * std::sin(angle),
                                   3.0 + 0.4 * std::sin(1.5 * angle),
                                   0.3 * std::sin(0.5 * angle));
    const double warm_light_radius = 0.6 + 0.1 * std::sin(2.0 * angle);
    const double warm_light_pulse = 1.0 + 0.2 * std::sin(2.0 * angle);
    const double orbit_radius = 1.5;
    Vec3 look_from(3.0 + orbit_radius * (std::cos(angle) - 1.0),
                   2.3 + 0.4 * std::sin(0.5 * angle),
                   3.2 + orbit_radius * std::sin(angle));
    Vec3 look_at(center_position.x,
                 center_position.y + 0.15,
                 center_position.z - 0.2);

    // Materials
    std::vector<Material> h_materials;
    h_materials.push_back({MAT_CHECKER, Vec3(0.2, 0.3, 0.1), Vec3(0.9, 0.9, 0.9), 0.0, 1.0, 3.0}); // 0 ground
    h_materials.push_back({MAT_GLOSSY, Vec3(0.2, 0.3, 0.8), Vec3(0.9, 0.9, 1.0), 0.1, 1.0, 0.7});   // 1 center
    h_materials.push_back({MAT_DIELECTRIC, Vec3(1.0, 1.0, 1.0), Vec3(), 0.0, 1.5, 0.0});             // 2 glass
    h_materials.push_back({MAT_METAL, Vec3(0.8, 0.6, 0.2), Vec3(), 0.05, 1.0, 0.0});                 // 3 metal
    h_materials.push_back({MAT_EMISSIVE, Vec3(3.5, 3.8, 4.2), Vec3(), 0.0, 1.0, 0.0});               // 4 overhead cool light
    h_materials.push_back({MAT_EMISSIVE, Vec3(2.8, 1.4, 0.4) * warm_light_pulse, Vec3(), 0.0, 1.0, 0.0}); // 5 warm light
    h_materials.push_back({MAT_CHECKER, Vec3(0.55, 0.5, 0.45), Vec3(0.85, 0.85, 0.9), 0.0, 1.0, 8.0}); // 6 mesh texture
    h_materials.push_back({MAT_EMISSIVE, Vec3(0.25, 0.35, 0.8), Vec3(), 0.0, 1.0, 0.0});             // 7 dusk fill dome
    h_materials.push_back({MAT_EMISSIVE, Vec3(0.9, 0.45, 0.2), Vec3(), 0.0, 1.0, 0.0});              // 8 ember rim light

    // Scene (mirrors CPU layout roughly)
    std::vector<Sphere> h_spheres;
    h_spheres.push_back({Vec3(0.0, -100.5, -1.0), 100.0, 0}); // ground
    h_spheres.push_back({center_position, 0.5, 1});           // center
    h_spheres.push_back({Vec3(-1.0, 0.0, -1.0), 0.5, 2});     // glass outer
    h_spheres.push_back({Vec3(-1.0, 0.0, -1.0), -0.45, 2});   // glass inner
    h_spheres.push_back({Vec3(1.0, 0.0, -1.0), 0.5, 3});      // metal
    h_spheres.push_back({Vec3(0.0, 5.5, -1.5), 1.7, 4});      // overhead cool light
    h_spheres.push_back({warm_light_position, warm_light_radius, 5}); // warm light
    h_spheres.push_back({Vec3(6.0, 7.0, 3.0), 4.0, 7});       // dusk fill
    h_spheres.push_back({Vec3(-8.0, 4.5, -12.0), 3.0, 8});    // ember rim

    // Import OBJ mesh (Armardillo) and place it near the origin
    std::vector<Triangle> h_tris;
    std::vector<BVHNode> h_nodes;
    {
        const std::string obj_path = "/home/cxh/Documents/computer_graphics/Proj-2-Mesh-Simplification/assets/armadillo.obj";
        std::ifstream in(obj_path);
        if (!in) {
            std::cerr << "Failed to open OBJ: " << obj_path << "\n";
        } else {
            std::vector<Vec3> positions;
            std::string line;
            while (std::getline(in, line)) {
                if (line.size() < 2) continue;
                std::istringstream iss(line);
                char tag;
                iss >> tag;
                if (tag == 'v') {
                    double x, y, z;
                    iss >> x >> y >> z;
                    positions.emplace_back(x, y, z);
                }
            }
            in.clear();
            in.seekg(0, std::ios::beg);

            Vec3 pmin(1e30, 1e30, 1e30), pmax(-1e30, -1e30, -1e30);
            for (const auto& p : positions) {
                pmin.x = fmin(pmin.x, p.x); pmin.y = fmin(pmin.y, p.y); pmin.z = fmin(pmin.z, p.z);
                pmax.x = fmax(pmax.x, p.x); pmax.y = fmax(pmax.y, p.y); pmax.z = fmax(pmax.z, p.z);
            }
            const Vec3 center = (pmin + pmax) * 0.5;
            const Vec3 extent = pmax - pmin;
            double scale = extent.y > 0 ? (1.0 / extent.y) : 1.0; // normalize height to 1
            const double target_height = 1.2;
            scale *= target_height;
            // second pass: read faces and emit triangles
            while (std::getline(in, line)) {
                if (line.size() < 2) continue;
                std::istringstream iss(line);
                char tag;
                iss >> tag;
                if (tag == 'f') {
                    std::string a, b, c;
                    iss >> a >> b >> c;
                    if (a.empty() || b.empty() || c.empty()) continue;
                    auto parse_index = [](const std::string& token) {
                        std::istringstream t(token);
                        std::string idx;
                        std::getline(t, idx, '/');
                        return static_cast<int>(std::stoi(idx)) - 1;
                    };
                    const int ia = parse_index(a);
                    const int ib = parse_index(b);
                    const int ic = parse_index(c);
                    if (ia < 0 || ib < 0 || ic < 0 || ia >= (int)positions.size() || ib >= (int)positions.size() || ic >= (int)positions.size()) continue;
                    auto xf = [&](const Vec3& v) {
                        Vec3 p = (v - center) * scale;
                        return Vec3(p.x, p.y - (pmin.y - center.y) * scale, p.z); // lift so bottom sits near y=0
                    };
                    Vec3 a3 = xf(positions[ia]);
                    Vec3 b3 = xf(positions[ib]);
                    Vec3 c3 = xf(positions[ic]);
                    Triangle tri;
                    tri.v0 = a3 + Vec3(0.0, 0.0, -1.5);
                    tri.v1 = b3 + Vec3(0.0, 0.0, -1.5);
                    tri.v2 = c3 + Vec3(0.0, 0.0, -1.5);
                    tri.normal = normalize(cross(tri.v1 - tri.v0, tri.v2 - tri.v0));
                    tri.material_idx = 6;
                    h_tris.push_back(tri);
                }
            }
            if (!h_tris.empty()) {
                build_bvh(h_tris, h_nodes);
            }
            std::cerr << "Loaded OBJ with " << h_tris.size() << " triangles\n";
        }
    }

    // Camera (animated orbit around the scene)
    Vec3 vup(0.0, 1.0, 0.0);
    double focus_dist = (look_from - look_at).length();
    double aperture = 0.12;
    Camera camera(look_from, look_at, vup, 25.0, aspect_ratio, aperture, focus_dist);

    size_t fb_size = image_width * image_height * sizeof(Vec3);
    Vec3* fb;
    CUDA_CHECK(cudaMalloc(&fb, fb_size));

    Sphere* d_spheres = nullptr;
    Triangle* d_tris = nullptr;
    BVHNode* d_nodes = nullptr;
    Material* d_materials = nullptr;
    CUDA_CHECK(cudaMalloc(&d_spheres, h_spheres.size() * sizeof(Sphere)));
    if (!h_tris.empty()) {
        CUDA_CHECK(cudaMalloc(&d_tris, h_tris.size() * sizeof(Triangle)));
        CUDA_CHECK(cudaMalloc(&d_nodes, h_nodes.size() * sizeof(BVHNode)));
    }
    CUDA_CHECK(cudaMalloc(&d_materials, h_materials.size() * sizeof(Material)));
    CUDA_CHECK(cudaMemcpy(d_spheres, h_spheres.data(), h_spheres.size() * sizeof(Sphere), cudaMemcpyHostToDevice));
    if (!h_tris.empty()) {
        CUDA_CHECK(cudaMemcpy(d_tris, h_tris.data(), h_tris.size() * sizeof(Triangle), cudaMemcpyHostToDevice));
        CUDA_CHECK(cudaMemcpy(d_nodes, h_nodes.data(), h_nodes.size() * sizeof(BVHNode), cudaMemcpyHostToDevice));
    }
    CUDA_CHECK(cudaMemcpy(d_materials, h_materials.data(), h_materials.size() * sizeof(Material), cudaMemcpyHostToDevice));

    dim3 threads(16, 16);
    const int tile_height = 64; // render in vertical tiles to report progress
    for (int y0 = 0; y0 < image_height; y0 += tile_height) {
        int y1 = std::min(y0 + tile_height, image_height);
        dim3 blocks((image_width + threads.x - 1) / threads.x,
                    ((y1 - y0) + threads.y - 1) / threads.y);

        render_kernel<<<blocks, threads>>>(fb,
                                           image_width,
                                           image_height,
                                           y0,
                                           y1,
                                           samples_per_pixel,
                                           max_depth,
                                           d_spheres,
                                           (int)h_spheres.size(),
                                           d_tris,
                                           (int)h_tris.size(),
                                           d_nodes,
                                           (int)h_nodes.size(),
                                           d_materials,
                                           camera);
        CUDA_CHECK(cudaGetLastError());
        CUDA_CHECK(cudaDeviceSynchronize());

        const double progress = (double)(y1) / (double)image_height;
        int bar_width = 40;
        int filled = static_cast<int>(progress * bar_width);
        std::cout << "\r[";
        for (int i = 0; i < bar_width; ++i) std::cout << (i < filled ? '=' : ' ');
        std::cout << "] " << std::fixed << std::setprecision(1) << (progress * 100.0) << "%" << std::flush;
    }
    std::cout << "\n";

    std::vector<Vec3> h_fb(image_width * image_height);
    CUDA_CHECK(cudaMemcpy(h_fb.data(), fb, fb_size, cudaMemcpyDeviceToHost));

    CUDA_CHECK(cudaFree(d_spheres));
    if (d_tris) CUDA_CHECK(cudaFree(d_tris));
    if (d_nodes) CUDA_CHECK(cudaFree(d_nodes));
    CUDA_CHECK(cudaFree(d_materials));
    CUDA_CHECK(cudaFree(fb));

    // Write PPM
    std::filesystem::path output_ppm = cli_opts.output_path.empty()
        ? std::filesystem::path("output") / "basic_cuda.ppm"
        : std::filesystem::path(cli_opts.output_path);
    if (output_ppm.has_parent_path()) {
        std::filesystem::create_directories(output_ppm.parent_path());
    }

    std::ofstream out(output_ppm);
    out << "P3\n" << image_width << " " << image_height << "\n255\n";
    for (int j = image_height - 1; j >= 0; --j) {
        for (int i = 0; i < image_width; ++i) {
            Vec3 c = h_fb[j * image_width + i];
            c.x = fmin(fmax(c.x, 0.0), 0.999);
            c.y = fmin(fmax(c.y, 0.0), 0.999);
            c.z = fmin(fmax(c.z, 0.0), 0.999);
            int ir = static_cast<int>(255.999 * c.x);
            int ig = static_cast<int>(255.999 * c.y);
            int ib = static_cast<int>(255.999 * c.z);
            out << ir << ' ' << ig << ' ' << ib << '\n';
        }
    }
    std::cout << "GPU render saved to " << output_ppm << "\n";
    return 0;
}
