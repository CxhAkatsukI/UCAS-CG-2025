#!/usr/bin/env bash
set -euo pipefail

FRAMES=48
TARGET="both"
SKIP_BUILD=0
CUDA_COMPILER_ENV="${CUDA_COMPILER:-}"
MAX_RETRIES=3

usage() {
    cat <<'EOF'
Usage: render_animation.sh [options]
  --frames N          Number of frames to render (default: 48)
  --target NAME       cpu | cuda | both (default: both)
  --skip-build        Use existing binaries without rebuilding
  --cuda-compiler EXE Point CMake at a specific nvcc
  --retries N         How many times to retry a failed frame (default: 3)
EOF
}

while [[ $# -gt 0 ]]; do
    case "$1" in
        --frames)
            FRAMES="$2"
            shift 2
            ;;
        --target)
            TARGET="$(echo "$2" | tr 'A-Z' 'a-z')"
            shift 2
            ;;
        --skip-build)
            SKIP_BUILD=1
            shift
            ;;
        --cuda-compiler)
            CUDA_COMPILER_ENV="$2"
            shift 2
            ;;
        --retries)
            MAX_RETRIES="$2"
            shift 2
            ;;
        --help|-h)
            usage
            exit 0
            ;;
        *)
            echo "Unknown option: $1" >&2
            usage >&2
            exit 1
            ;;
    esac
done

if ! [[ "$FRAMES" =~ ^[0-9]+$ ]] || [[ "$FRAMES" -le 0 ]]; then
    echo "--frames must be a positive integer" >&2
    exit 1
fi

if ! [[ "$MAX_RETRIES" =~ ^[0-9]+$ ]] || [[ "$MAX_RETRIES" -le 0 ]]; then
    echo "--retries must be a positive integer" >&2
    exit 1
fi

case "$TARGET" in
    cpu)
        targets=(cpu)
        ;;
    cuda)
        targets=(cuda)
        ;;
    both)
        targets=(cpu cuda)
        ;;
    *)
        echo "--target must be one of cpu|cuda|both" >&2
        exit 1
        ;;
esac

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
PROJECT_ROOT="$SCRIPT_DIR/.."
BUILD_DIR="$PROJECT_ROOT/build"
OUTPUT_DIR="$PROJECT_ROOT/output"
CPU_BIN="$BUILD_DIR/raytracer"
CUDA_BIN="$BUILD_DIR/raytracer_cuda"
CPU_ANIM_DIR="$OUTPUT_DIR/anim_cpu"
CUDA_ANIM_DIR="$OUTPUT_DIR/anim_cuda"

if command -v magick >/dev/null 2>&1; then
    CONVERT_CMD=(magick)
elif command -v convert >/dev/null 2>&1; then
    CONVERT_CMD=(convert)
else
    echo "ImageMagick (magick/convert) not found in PATH" >&2
    exit 1
fi

log() {
    printf '[anim] %s\n' "$*" >&2
}

configure_and_build() {
    local cmake_args=(-S "$PROJECT_ROOT" -B "$BUILD_DIR")
    if [[ -n "$CUDA_COMPILER_ENV" ]]; then
        cmake_args+=("-DCMAKE_CUDA_COMPILER=${CUDA_COMPILER_ENV}")
    fi

    cmake "${cmake_args[@]}"

    local build_targets=()
    for entry in "${targets[@]}"; do
        case "$entry" in
            cpu) build_targets+=(raytracer) ;;
            cuda) build_targets+=(raytracer_cuda) ;;
        esac
    done

    if ((${#build_targets[@]} > 0)); then
        cmake --build "$BUILD_DIR" --target "${build_targets[@]}"
    fi
}

prepare_anim_dir() {
    local dir=$1
    mkdir -p "$dir"
    rm -f "$dir"/frame_*.ppm "$dir"/frame_*.png 2>/dev/null || true
}

run_renderer() {
    local target=$1
    local bin=$2
    local frame=$3
    local ppm_path=$4
    local frame_tag=$5

    local attempt=1
    while (( attempt <= MAX_RETRIES )); do
        if "$bin" --frame "$frame" --frames "$FRAMES" --output "$ppm_path"; then
            return 0
        fi
        log "$target frame ${frame_tag} failed (attempt ${attempt}/${MAX_RETRIES}); retrying"
        (( attempt++ ))
    done
    return 1
}

convert_frame() {
    local ppm_path=$1
    local png_path=$2
    local target=$3
    local frame_tag=$4

    if "${CONVERT_CMD[@]}" "$ppm_path" "$png_path" >/dev/null 2>&1; then
        return 0
    fi
    log "$target frame ${frame_tag}: PNG conversion failed (leaving PPM)"
    return 1
}

render_sequence() {
    local target=$1
    local bin=$2
    local anim_dir=$3

    prepare_anim_dir "$anim_dir"

    local failed_frames=()
    for ((frame = 0; frame < FRAMES; ++frame)); do
        printf -v frame_tag "%04d" "$frame"
        local ppm_path="$anim_dir/frame_${frame_tag}.ppm"
        local png_path="$anim_dir/frame_${frame_tag}.png"

        if ! run_renderer "$target" "$bin" "$frame" "$ppm_path" "$frame_tag"; then
            failed_frames+=("$frame_tag")
            continue
        fi

        convert_frame "$ppm_path" "$png_path" "$target" "$frame_tag" || true
    done

    if ((${#failed_frames[@]} > 0)); then
        printf 'Frames failed for %s: %s\n' "$target" "${failed_frames[*]}" >&2
        return 1
    fi

    printf '%s frames stored in %s\n' "${target^^}" "$anim_dir"
}

if [[ $SKIP_BUILD -eq 0 ]]; then
    configure_and_build
fi

overall_status=0
for entry in "${targets[@]}"; do
    case "$entry" in
        cpu)
            if ! [[ -x "$CPU_BIN" ]]; then
                echo "CPU binary not found at $CPU_BIN" >&2
                exit 1
            fi
            render_sequence "cpu" "$CPU_BIN" "$CPU_ANIM_DIR" || overall_status=1
            ;;
        cuda)
            if ! [[ -x "$CUDA_BIN" ]]; then
                echo "CUDA binary not found at $CUDA_BIN" >&2
                exit 1
            fi
            render_sequence "cuda" "$CUDA_BIN" "$CUDA_ANIM_DIR" || overall_status=1
            ;;
    esac
done

exit $overall_status
