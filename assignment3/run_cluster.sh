#!/usr/bin/env bash
# run_cluster.sh — runs on the master container
#
# 1. Starts sshd (workers may SSH back to master)
# 2. Waits until all worker nodes accept SSH connections
# 3. Writes a PVM hostfile and starts pvmd3 (which SSHes to each worker
#    and launches pvmd3 there, forming a virtual machine)
# 4. Runs pvm_demo across all nodes
# 5. Halts PVM cleanly
set -euo pipefail

export PVM_ROOT=/opt/pvm3
export PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch)
export PVM_ALLOW_ROOT=1
export PVM_RSH=/usr/local/bin/pvm_ssh
export PATH=$PATH:$PVM_ROOT/lib:$PVM_ROOT/lib/$PVM_ARCH:$PVM_ROOT/bin/$PVM_ARCH

WORKERS="${PVM_WORKERS:-pvm-node1 pvm-node2 pvm-node3}"
PVMD=$PVM_ROOT/lib/$PVM_ARCH/pvmd3

# ── start sshd on master ──────────────────────────────────────────────
echo "[master] Starting SSH daemon..."
/usr/sbin/sshd

# ── wait for worker SSH services ─────────────────────────────────────
echo "[master] Waiting for worker SSH services..."
for host in $WORKERS; do
    printf "  %-15s" "$host"
    ok=0
    for i in $(seq 1 30); do
        if ssh -o StrictHostKeyChecking=no -o ConnectTimeout=2 \
               -o BatchMode=yes root@"$host" true 2>/dev/null; then
            echo "OK"
            ok=1
            break
        fi
        sleep 1
    done
    [ $ok -eq 1 ] || { echo "TIMEOUT — is $host running?"; exit 1; }
done

# ── write PVM hostfile ────────────────────────────────────────────────
# dx= path where pvmd3 lives on the remote host
# ep= path where task executables live on the remote host
HOSTFILE=/tmp/pvmhosts
{
    for host in $WORKERS; do
        printf '%s dx=%s ep=%s\n' \
            "$host" \
            "$PVM_ROOT/lib/$PVM_ARCH" \
            "$PVM_ROOT/bin/$PVM_ARCH"
    done
} > "$HOSTFILE"

echo ""
echo "[master] PVM hostfile:"
cat "$HOSTFILE"

# ── start PVM daemon ──────────────────────────────────────────────────
echo ""
echo "[master] Starting pvmd3 (will SSH into each worker to start remote pvmd3)..."
"$PVMD" "$HOSTFILE" &
sleep 4   # let daemons handshake

# ── run the demo ──────────────────────────────────────────────────────
echo ""
echo "[master] Launching pvm_demo..."
/workspace/pvm_demo
EXIT_CODE=$?

# ── halt PVM ─────────────────────────────────────────────────────────
echo ""
echo "[master] Halting PVM..."
printf 'halt\n' | pvm 2>/dev/null || true

exit $EXIT_CODE
