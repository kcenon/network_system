#!/usr/bin/env bash
# Long-running single-process soak driver for network_system (Tier A CI & Tier B 24h Docker soak).
# Runs kcenon_alloc_and_soak in --soak-continuous mode as a single persistent process so RSS/FD
# leaks accumulate across iterations rather than being reclaimed on short child process exit.
set -euo pipefail

BUILD_DIR="${1:-build-soak}"
ALLOC_BIN="${BUILD_DIR}/kcenon_alloc_and_soak"

if [[ ! -x "${ALLOC_BIN}" ]]; then
  echo "Error: soak binary not found in ${BUILD_DIR}" >&2
  exit 2
fi

exec "${ALLOC_BIN}" --soak-continuous
