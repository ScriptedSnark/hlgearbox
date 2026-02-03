#!/usr/bin/env bash
set -euo pipefail

script_dir="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"
pushd "$script_dir" >/dev/null

if ! command -v docker >/dev/null 2>&1; then
  echo "docker is not installed or not in PATH" >&2
  popd >/dev/null
  exit 1
fi

echo "Building..."
if ! docker run --rm -v "$PWD:/home/src" hlps2-builder make clean all; then
  rc=$?
  echo "Build failed with exit code $rc." >&2
  popd >/dev/null
  exit $rc
fi

popd >/dev/null
exit 0
