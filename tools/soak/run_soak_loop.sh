#!/usr/bin/env bash
# Continuous soak driver for network_system (Tier A CI diagnostic & Tier B 24h Docker soak).
# Runs kcenon_alloc_and_soak and kcenon_test_resilience in a loop until SIGTERM/SIGINT.
set -euo pipefail

BUILD_DIR="${1:-build-soak}"
ALLOC_BIN="${BUILD_DIR}/kcenon_alloc_and_soak"
RESILIENCE_BIN="${BUILD_DIR}/kcenon_test_resilience"

if [[ ! -x "${ALLOC_BIN}" || ! -x "${RESILIENCE_BIN}" ]]; then
  echo "Error: soak binaries not found in ${BUILD_DIR}" >&2
  exit 2
fi

STOP=0
CHILD_PID=""
handle_stop() {
  STOP=1
  if [[ -n "${CHILD_PID}" ]]; then
    kill -TERM "${CHILD_PID}" 2>/dev/null || true
  fi
}
trap handle_stop TERM INT

run_step() {
  "$@" > /dev/null &
  CHILD_PID=$!
  local rc=0
  wait "${CHILD_PID}" || rc=$?
  CHILD_PID=""
  if [[ "${STOP}" -ne 0 ]]; then
    return 0
  fi
  return "${rc}"
}

ITER=0
while [[ "${STOP}" -eq 0 ]]; do
  ITER=$((ITER + 1))
  run_step "${ALLOC_BIN}"
  [[ "${STOP}" -ne 0 ]] && break
  run_step "${RESILIENCE_BIN}"
  if (( ITER % 10 == 0 )); then
    echo "[soak] completed ${ITER} iterations"
  fi
done

echo "[soak] clean shutdown after ${ITER} iterations"
exit 0
