# UCAS Computer Graphics Labs

This repository aggregates the first three programming projects for the UCAS Computer Graphics course. Each subfolder remains self-contained with its own assets, scripts, and LaTeX report sources so you can build or grade modules independently.

## Repository Layout

```
computer_graphics/
├── Proj-1-OpenGL-Basics/          # Immediate-mode OpenGL warm-up scenes
├── Proj-2-Mesh-Simplification/    # QEM-based surface simplifier (C++/CMake)
├── Proj-3-Ray-Tracing/            # Path-tracing renderer with optional CUDA back-end
├── latex_graphs/                  # Personal notes (ignored)
└── review/                        # Course review material (ignored)
```

## Project Highlights & How to Run

### Proj-1-OpenGL-Basics
- Contains three GLUT demos (`basic`, `interactive`, `test`) that explore immediate-mode drawing, transformations, and input handling.
- Build (example for the basic scene):
  ```bash
  cd Proj-1-OpenGL-Basics/basic
  g++ basic.cpp -lGL -lGLU -lglut -o main
  ./main
  ```
- Repeat for `interactive/interactive.cpp` and `test/test.cpp` if you need the other executables. Each folder keeps its own `main` binary out of convenience; recompile when switching platforms.

### Proj-2-Mesh-Simplification
- Implements Quadric Error Metrics (QEM) simplification on top of a lightweight half-edge mesh toolkit (`meshark`).
- Dependencies: CMake ≥ 3.16 and a C++17 toolchain. Third-party headers live under `external/`.
- Build & test:
  ```bash
  cd Proj-2-Mesh-Simplification
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build -j
  ./build/mesh_simplifier --input assets/armadillo.obj --target 5000
  ```
- Utility scripts `run_edge_tests.sh` and `run_simplification_tests.sh` automate the grading scenarios described in the report.

### Proj-3-Ray-Tracing
- Full path tracer with BVH acceleration, textured BRDFs, light-emitting primitives, animation CLI, and CUDA fast-path.
- CPU build:
  ```bash
  cd Proj-3-Ray-Tracing
  cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
  cmake --build build -j
  ./build/raytracer --output output/basic.ppm
  ```
- CUDA build (optional):
  ```bash
  cmake -S . -B build_cuda -DCMAKE_BUILD_TYPE=Release
  cmake --build build_cuda --target raytracer_cuda -j
  ./build_cuda/raytracer_cuda --output output/basic_cuda.ppm
  ```
- See `Proj-3-Ray-Tracing/README.md` and `experiment_report/` for integrator details and sample renders.

## Reports & Deliverables
- Each project folder contains an `experiment_report/` subdirectory with the LaTeX source submitted to the instructors.
- Rendered outputs under `Proj-?-*/output/` are versioned intentionally so graders can reproduce the figures.

## Git Notes
- Legacy standalone repos from the earlier workflow are preserved inside `Proj-1-OpenGL-Basics/.git_proj1_backup/` and `Proj-2-Mesh-Simplification/.git_proj2_backup/`. Rename them back to `.git` if you ever need the old history in isolation.
- The top-level `.gitignore` keeps auxiliary research folders (`latex_graphs`, `review`) out of the monorepo while allowing important render outputs to stay tracked.
