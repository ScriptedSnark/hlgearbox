#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
pushd "$script_dir" >/dev/null

if ! command -v docker >/dev/null 2>&1; then
  echo "docker is not installed or not in PATH" >&2
  popd >/dev/null
  exit 1
fi

echo "Building Docker image 'hlps2-builder'..."
ps2gl_source=${1:-../ps2gl}
if [[ ! -f "$ps2gl_source/CMakeLists.txt" ]]; then
  echo "Usage: $0 /path/to/ps2gl" >&2
  exit 1
fi

if docker buildx build --load --build-context "ps2gl=$ps2gl_source" -t hlps2-builder .; then
  echo "Docker image build done."
else
  rc=$?
  echo "Docker build failed with exit code $rc." >&2
  popd >/dev/null
  exit $rc
fi

popd >/dev/null
exit 0
