#!/usr/bin/env bash
set -euo pipefail
SCRIPT_DIR="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
PRESET="${1:-linux-release}"
shift || true
exec python3 "${SCRIPT_DIR}/qtbuild.py" build --preset "${PRESET}" "$@"
