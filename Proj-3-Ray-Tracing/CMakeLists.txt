cmake_minimum_required(VERSION 3.16)
project(Proj3RayTracer VERSION 0.1.0 LANGUAGES CXX)

# Enable CUDA if available for the GPU prototype target.
include(CheckLanguage)
check_language(CUDA)
if(CMAKE_CUDA_COMPILER)
    enable_language(CUDA)
endif()

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

add_executable(raytracer
    src/main.cpp
    src/render/renderer.cpp
    src/material/material.cpp
    src/scene/triangle_mesh.cpp
)

target_include_directories(raytracer
    PRIVATE
        ${PROJECT_SOURCE_DIR}/include
)

if(CMAKE_CUDA_COMPILER)
  set(CMAKE_CUDA_STANDARD 17)
  set(CMAKE_CUDA_STANDARD_REQUIRED ON)
    # Target Ada architecture (e.g., RTX 4080 ~ compute capability 8.9). Adjust if needed.
    set(CMAKE_CUDA_ARCHITECTURES 89)
  add_executable(raytracer_cuda
      src/cuda/main.cu
  )
  target_include_directories(raytracer_cuda
      PRIVATE
          ${PROJECT_SOURCE_DIR}/include
  )
  # Use separable compilation for device code where needed.
  set_target_properties(raytracer_cuda PROPERTIES CUDA_SEPARABLE_COMPILATION ON)
endif()
