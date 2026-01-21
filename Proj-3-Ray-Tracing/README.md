# UCAS CG Lab 3 – Ray Tracing Renderer

This repository hosts the third assignment for the UCAS Computer Graphics course. It contains a physically based ray tracer implemented in modern C++17 with an optional CUDA fast-path. The code mirrors the architecture described in the written lab report (see `experiment_report/main.tex`) and demonstrates how to transition from mathematical foundations to a fully featured renderer capable of still images and simple animation sweeps.

Key highlights:
- Clean separation between math core, scene representation, and rendering pipeline for incremental development.
- Multiple BRDF models (`Lambertian`, `Metal`, `Dielectric`, `Glossy`) plus textured and emissive materials, driven by a small CLI scene setup in `src/main.cpp`.
- Bounding Volume Hierarchy acceleration (`scene/bvh.hpp`) to keep path-tracing responsive even with the imported armadillo mesh.
- Optional CUDA prototype (`src/cuda/main.cu`) that mirrors the CPU integrator for high-sample renders.
- Automation scripts (`scripts/*.sh`) for previews, animation rendering, and regression testing.

## Repository Layout

```
Proj-3-Ray-Tracing/
├── assets/              # HDRIs, OBJ models, environment textures
├── include/             # Public headers shared by CPU / CUDA builds
├── experiment_report/   # LaTeX source of the course write-up
├── output/              # Saved PPM frames (kept under version control)
├── scripts/             # Bash helpers for quick previews & animation
├── shaders/             # Reserved for future GPU experiments
├── src/
│   ├── core/            # vec3, ray, random sampling utilities
│   ├── material/        # BRDF implementations and textures
│   ├── render/          # Camera, renderer, multithreaded integrator
│   ├── scene/           # Geometry, BVH, triangle mesh loader
│   └── cuda/            # Standalone CUDA reference renderer
├── CMakeLists.txt
└── README.md
```

## Build Requirements

- CMake ≥ 3.16
- A C++17 toolchain (tested with GCC 12 and Clang 17)
- Optional: NVIDIA GPU with CUDA 11+ if you want to compile `raytracer_cuda`

## Build & Run (CPU)

```bash
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build -j
./build/raytracer --output output/basic.ppm
```

The default scene contains animated spheres, an armadillo mesh (loaded from `../Proj-2-Mesh-Simplification/assets/armadillo.obj` if present), and multiple area lights. The renderer writes a PPM file; convert it with ImageMagick or open it in any viewer that supports the format.

## Build & Run (CUDA)

```bash
cmake -S . -B build_cuda -DCMAKE_BUILD_TYPE=Release
cmake --build build_cuda --target raytracer_cuda -j
./build_cuda/raytracer_cuda --output output/basic_cuda.ppm
```

Notes:
- CMake automatically checks for a CUDA compiler. If none is found, the CUDA target is skipped.
- The default architecture flag targets Ada GPUs (`sm_89`). Adjust `CMAKE_CUDA_ARCHITECTURES` in `CMakeLists.txt` when compiling for older devices.

## Command-Line Interface

Both CPU and CUDA executables accept the same arguments:

| Flag | Description |
| --- | --- |
| `--output <path>` | Where to store the resulting PPM file (directories auto-created). |
| `--frames <N>` | Enable animation mode and define the total frame count. |
| `--frame <i>` | Render a specific frame index when generating sequences. |

Example animation workflow:

```bash
cmake --build build -j
for i in $(seq 0 119); do
	./build/raytracer --frames 120 --frame $i --output output/anim_cpu/frame_$(printf "%04d" $i).ppm
done
```

The helper scripts under `scripts/` wrap this logic:
- `scripts/quick_preview.sh` renders a low-sample preview.
- `scripts/render_animation.sh` sweeps over `--frames/--frame` to populate `output/anim_cpu` or `output/anim_cuda`.
- `scripts/test_render.sh` is useful for sanity checks before handing in.

## Outputs & Post-Processing

Rendered PPM files are committed under `output/` so the course instructors can verify reference results. When experimenting locally, feel free to create additional subfolders; `.gitignore` only skips temporary previews inside `output/tmp/`.

To convert PPM to PNG on Linux:

```bash
magick output/basic.ppm output/basic.png
```

## Further Reading

- The math and system design rationale are documented in detail in `experiment_report/main.tex`.
- Each major subsystem has inline documentation in the corresponding header under `include/`.
