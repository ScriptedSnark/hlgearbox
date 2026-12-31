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
if ! docker build -t hlps2-builder .; then
  rc=$?
  echo "Docker build failed with exit code $rc." >&2
  popd >/dev/null
  exit $rc
fi

echo "Docker image build done."
popd >/dev/null
exit 0
