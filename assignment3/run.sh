#!/usr/bin/env bash
# run.sh — build, start PVM daemon, run Monte Carlo demo, halt PVM
set -euo pipefail

export PVM_ROOT=/opt/pvm3
export PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch)
export PVM_ALLOW_ROOT=1
export PATH=$PATH:$PVM_ROOT/lib:$PVM_ROOT/lib/$PVM_ARCH:$PVM_ROOT/bin/$PVM_ARCH

PVMD=$PVM_ROOT/lib/$PVM_ARCH/pvmd3

echo "=== Preparing output directory ==="
mkdir -p /workspace/output

echo "=== Building pvm_demo ==="
make -C /workspace install

echo ""
echo "=== Starting PVM daemon ($PVM_ARCH, single-host mode) ==="
"$PVMD" &
PVMD_PID=$!
sleep 2   # give pvmd3 time to create /tmp/pvmd.0

echo ""
echo "=== Running pvm_demo ==="
/workspace/pvm_demo

echo ""
echo "=== Halting PVM ==="
printf 'halt\n' | pvm 2>/dev/null || kill "$PVMD_PID" 2>/dev/null || true

echo "Done."
