#!/usr/bin/env bash
# start_node.sh — run on each worker container
# Starts sshd so the PVM master can log in and launch pvmd3 here.
set -euo pipefail

export PVM_ROOT=/opt/pvm3
export PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch)
export PVM_ALLOW_ROOT=1
export PATH=$PATH:$PVM_ROOT/lib:$PVM_ROOT/lib/$PVM_ARCH:$PVM_ROOT/bin/$PVM_ARCH

echo "[$(hostname)] Starting SSH daemon..."
/usr/sbin/sshd

echo "[$(hostname)] Node ready — waiting for PVM master to connect."
# Stay alive; pvmd3 will be started remotely by the master's pvmd via SSH
tail -f /dev/null
