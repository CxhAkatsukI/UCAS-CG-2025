#!/usr/bin/env bash
set -euo pipefail

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
PROJECT_ROOT="$SCRIPT_DIR/.."
BUILD_DIR="$PROJECT_ROOT/build"
OUTPUT_DIR="$PROJECT_ROOT/output"
CPU_BIN="$BUILD_DIR/raytracer"
CUDA_BIN="$BUILD_DIR/raytracer_cuda"
CPU_PPM="$OUTPUT_DIR/basic.ppm"
CPU_PNG="$OUTPUT_DIR/basic.png"
CUDA_PPM="$OUTPUT_DIR/basic_cuda.ppm"
CUDA_PNG="$OUTPUT_DIR/basic_cuda.png"

# Allow an optional override for the CUDA compiler via CUDA_COMPILER env var.
cmake_args=(-S "$PROJECT_ROOT" -B "$BUILD_DIR")
if [[ -n "${CUDA_COMPILER:-}" ]]; then
    cmake_args+=("-DCMAKE_CUDA_COMPILER=${CUDA_COMPILER}")
fi

mkdir -p "$OUTPUT_DIR"

cmake "${cmake_args[@]}"
cmake --build "$BUILD_DIR" --target raytracer
cmake --build "$BUILD_DIR" --target raytracer_cuda

if command -v magick >/dev/null 2>&1; then
    CONVERT_CMD=(magick)
elif command -v convert >/dev/null 2>&1; then
    CONVERT_CMD=(convert)
else
    echo "ImageMagick (magick/convert) not found in PATH" >&2
    exit 1
fi

run_and_convert() {
    local executable=$1
    local ppm=$2
    local png=$3

    echo "Running ${executable}..."
    "${executable}"

    if [[ ! -f "${ppm}" ]]; then
        echo "Expected output ${ppm} not found" >&2
        exit 1
    fi

    echo "Converting ${ppm} -> ${png}"
    "${CONVERT_CMD[@]}" "${ppm}" "${png}"
}

run_and_convert "$CPU_BIN" "$CPU_PPM" "$CPU_PNG"
run_and_convert "$CUDA_BIN" "$CUDA_PPM" "$CUDA_PNG"

echo "CPU render: ${CPU_PNG}"
echo "CUDA render: ${CUDA_PNG}"
