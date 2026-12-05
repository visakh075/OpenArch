#!/usr/bin/env bash
# scripts/release.sh
# Local one-command Linux + Windows Docker release script using buildkit

set -euo pipefail

SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
ROOT_DIR="$(cd "${SCRIPT_DIR}/.." && pwd)"

if command -v docker >/dev/null 2>&1; then
    ENGINE="docker"
elif command -v podman >/dev/null 2>&1; then
    ENGINE="podman"
else
    echo "Error: Neither 'docker' nor 'podman' found in PATH." >&2
    exit 1
fi

VOL_FLAG="-v ${ROOT_DIR}:/workspace"
if [ "${ENGINE}" = "podman" ]; then
    VOL_FLAG="-v ${ROOT_DIR}:/workspace:z"
fi

echo "=========================================================="
echo " OpenArch Local Docker Release (Linux + Windows x64)"
echo "=========================================================="

echo "[1/3] Building Linux Qt6 Docker image..."
"${ENGINE}" build -t openarch-linux-qt6:latest -f "${ROOT_DIR}/buildkit/docker/Dockerfile.linux-qt6" "${ROOT_DIR}"

echo "[2/3] Building, testing, and packaging Linux release..."
"${ENGINE}" run --rm ${VOL_FLAG} openarch-linux-qt6:latest \
    bash -c "python3 buildkit/scripts/qtbuild.py build --preset linux-release && python3 buildkit/scripts/qtbuild.py test --preset linux-release && python3 buildkit/scripts/qtbuild.py package --preset linux-release --skip-build"

echo "[3/3] Building Windows MinGW-w64 Qt6 Docker image & packaging..."
"${ENGINE}" build -t openarch-win-qt6:latest -f "${ROOT_DIR}/buildkit/docker/Dockerfile.win-mingw-qt6" "${ROOT_DIR}"
"${ENGINE}" run --rm ${VOL_FLAG} openarch-win-qt6:latest \
    bash -c "python3 buildkit/scripts/qtbuild.py package --preset win-cross-release"

echo "Generating SHA256SUMS.txt..."
(
    cd "${ROOT_DIR}/releases"
    sha256sum OpenArch-* > SHA256SUMS.txt
    cat SHA256SUMS.txt
)

echo "=========================================================="
echo " Release artifacts ready in ${ROOT_DIR}/releases/"
echo "=========================================================="
