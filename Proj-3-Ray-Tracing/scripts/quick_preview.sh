#!/usr/bin/env bash
set -euo pipefail

FRAMES=12
FPS=6
TARGET="cpu"
SKIP_BUILD=0
CUDA_COMPILER_ENV="${CUDA_COMPILER:-}"

while [[ $# -gt 0 ]]; do
    case "$1" in
        --frames)
            FRAMES="$2"
            shift 2
            ;;
        --fps)
            FPS="$2"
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
        *)
            echo "Unknown option: $1" >&2
            exit 1
            ;;
    esac
done

if ! [[ "$FRAMES" =~ ^[0-9]+$ ]] || [[ "$FRAMES" -le 0 ]]; then
    echo "--frames must be a positive integer" >&2
    exit 1
fi

if ! [[ "$FPS" =~ ^[0-9]+$ ]] || [[ "$FPS" -le 0 ]]; then
    echo "--fps must be a positive integer" >&2
    exit 1
fi

case "$TARGET" in
    cpu|cuda|both)
        ;;
    *)
        echo "--target must be cpu, cuda, or both" >&2
        exit 1
        ;;
esac

SCRIPT_DIR=$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)
PROJECT_ROOT="$SCRIPT_DIR/.."
OUTPUT_DIR="$PROJECT_ROOT/output"
CPU_ANIM_DIR="$OUTPUT_DIR/anim_cpu"
CUDA_ANIM_DIR="$OUTPUT_DIR/anim_cuda"
CPU_VIDEO="$OUTPUT_DIR/preview_cpu.mp4"
CUDA_VIDEO="$OUTPUT_DIR/preview_cuda.mp4"

cmd=("$SCRIPT_DIR/render_animation.sh" "--frames" "$FRAMES" "--target" "$TARGET")
if [[ $SKIP_BUILD -eq 1 ]]; then
    cmd+=("--skip-build")
fi
if [[ -n "$CUDA_COMPILER_ENV" ]]; then
    cmd+=("--cuda-compiler" "$CUDA_COMPILER_ENV")
fi

"${cmd[@]}"

FFMPEG_BIN="/usr/bin/ffmpeg"
if [[ ! -x "$FFMPEG_BIN" ]]; then
    FFMPEG_BIN=$(command -v ffmpeg || true)
fi

if [[ -z "$FFMPEG_BIN" ]]; then
    echo "ffmpeg not found; skipping video conversion" >&2
    exit 0
fi

make_video() {
    local input_dir=$1
    local output_file=$2
    local label=$3

    if [[ ! -d "$input_dir" ]]; then
        return
    fi

    if compgen -G "$input_dir/frame_*.png" >/dev/null; then
        local codecs=(libx264 mpeg4)
        for codec in "${codecs[@]}"; do
            if "$FFMPEG_BIN" -y -framerate "$FPS" -pattern_type glob -i "$input_dir/frame_*.png" \
                -c:v "$codec" -pix_fmt yuv420p "$output_file" >/dev/null 2>&1; then
                echo "${label} preview video: $output_file (codec: $codec)"
                return
            fi
        done
        echo "ffmpeg failed to encode ${label} preview with libx264 and mpeg4" >&2
    fi
}

if [[ "$TARGET" == "cpu" || "$TARGET" == "both" ]]; then
    make_video "$CPU_ANIM_DIR" "$CPU_VIDEO" "CPU"
fi
if [[ "$TARGET" == "cuda" || "$TARGET" == "both" ]]; then
    make_video "$CUDA_ANIM_DIR" "$CUDA_VIDEO" "CUDA"
fi
