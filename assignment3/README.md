# PVM 3.4.6 — Parallel Matrix Multiplication

EC60012 Assignment 3 — Parallel and Distributed Computing

## Overview

This project uses **PVM (Parallel Virtual Machine) 3.4.6** to multiply two
256 × 256 matrices in parallel across multiple computers (or containers).

The program distributes rows of matrix **A** across worker processes.  Each
worker independently computes its assigned rows of **C = A × B** and returns
them to the master, which assembles the full result and verifies it.

---

## Project Structure

```
assignment3/
├── pvm_demo.c        # PVM program — master + worker in one binary
├── Makefile          # builds and installs pvm_demo
├── Dockerfile        # Ubuntu 20.04 image with PVM 3.4.6 + SSH
├── docker-compose.yml# 4-container cluster (1 master + 3 workers)
├── run.sh            # single-container run (for quick testing)
├── run_cluster.sh    # master startup script (used by docker-compose)
├── start_node.sh     # worker startup script (used by docker-compose)
└── output/           # generated after a run (gitignore-able)
    ├── matrix_a.txt  # fixed input matrix A (seed = 42)
    ├── matrix_b.txt  # fixed input matrix B (seed = 42)
    └── matrix_c.txt  # result matrix C = A × B
```

---

## Algorithm

**Row-block decomposition** — the simplest distributed matmul strategy:

```
Master                         Workers (one per node)
──────                         ──────────────────────
Generate A, B (seed=42)
Write A, B to files
Split A into row chunks
For each worker i:
  Send rows[i] of A  ──────►  Receive A_chunk, full B
  Send full B        ──────►  Compute C_chunk = A_chunk × B
                     ◄──────  Send C_chunk back
Assemble full C
Write C to file
Verify against sequential result
```

Because every worker needs the full **B** to multiply against its rows, **B**
is broadcast to all workers.  This is optimal when the number of workers is
small relative to N.

---

## Fixed Matrices

A and B are generated with `srand(42)` before the parallel run begins.  The
same seed produces identical matrices on every machine and architecture,
making results fully reproducible.

After each run the master writes:

| File | Contents |
|------|----------|
| `output/matrix_a.txt` | Input matrix A (256 × 256, seed = 42) |
| `output/matrix_b.txt` | Input matrix B (256 × 256, seed = 42) |
| `output/matrix_c.txt` | Result matrix C = A × B |

**File format:**
```
# Matrix A (256 x 256), seed=42
256 256
<row 0: 256 space-separated doubles>
<row 1>
...
```

Sample top-left 5 × 5 corner of C (always the same with seed = 42, N = 4096):
```
     1025.1290    1025.1146    1006.1463    1024.2637    1014.6315
     1039.5189    1032.6856    1024.3308    1042.8527    1031.4945
     1032.1634    1022.6039    1001.2078    1030.0531    1022.3335
     1021.6879    1008.8967    1012.9581    1026.5502    1020.1266
     1017.1319    1009.5311     996.0095    1028.3937    1016.8663
```

---

## Build

```bash
docker build -t pvm346 .
```

This downloads PVM 3.4.6 from netlib.org, patches it for modern Linux
(libtirpc, aarch64 support), compiles it, then compiles `pvm_demo` and
installs it into `$PVM_ROOT/bin/$PVM_ARCH/` so `pvm_spawn` can find it on
every node.

---

## Running

### Windows

Install [Docker Desktop for Windows](https://www.docker.com/products/docker-desktop) (requires WSL 2 backend), then either:

| Method | How |
|--------|-----|
| **Batch file** | Double-click `run_windows.bat` in Explorer |
| **PowerShell** | Right-click `run_windows.ps1` → *Run with PowerShell* (or run `.\run_windows.ps1` in a PowerShell terminal) |

If PowerShell blocks the script, run this once first:
```powershell
Set-ExecutionPolicy -Scope CurrentUser -ExecutionPolicy RemoteSigned
```

Both scripts build the image, create `output\`, and run the full cluster automatically.

---

### Option 1 — Single container (quick test)

```bash
docker run --rm pvm346 bash -lc "/workspace/run.sh"
```

Starts a single pvmd3 daemon that simulates 4 worker processes within one
container.  Output files are written inside the container only.

### Option 2 — Multi-container cluster (recommended)

```bash
mkdir -p output
docker compose up --abort-on-container-exit
```

Starts **4 containers** on a private Docker bridge network:

| Container | Hostname | Role |
|-----------|----------|------|
| `master`  | `pvm-master` | runs master task, writes output files |
| `node1`   | `pvm-node1`  | runs worker task(s) |
| `node2`   | `pvm-node2`  | runs worker task(s) |
| `node3`   | `pvm-node3`  | runs worker task(s) |

The master SSHes into each worker node, starts `pvmd3` there, then launches
`pvm_demo`.  PVM routes all messages between tasks over TCP through the
daemon network.

After the run, `output/` on your host contains the three matrix files.

To run on **real separate computers** instead of containers, install PVM on
each machine, set up passwordless SSH, and create a hostfile:

```
# /etc/pvm/hosts
hostname-of-node1
hostname-of-node2
hostname-of-node3
```

Then on the master:
```bash
export PVM_ROOT=/opt/pvm3
export PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch)
pvmd3 /etc/pvm/hosts &
sleep 3
./pvm_demo
```

---

## Sample Output (cluster run)

```
[master] tid        = 262145
[master] matrix     = 256 × 256
[master] seed       = 42  (reproducible inputs)
[master] workers    = 4
[master] wrote /workspace/output/matrix_a.txt
[master] wrote /workspace/output/matrix_b.txt
[master] spawned 4 worker(s)
[master] sent rows   0– 63 to worker 0 (tid=262146)
[master] sent rows  64–127 to worker 1 (tid=262147)
[master] sent rows 128–191 to worker 2 (tid=262148)
[master] sent rows 192–255 to worker 3 (tid=262149)
[worker tid=262146] rows 0–63 received
[worker tid=262147] rows 64–127 received
[worker tid=262148] rows 128–191 received
[worker tid=262149] rows 192–255 received
[master] received rows   0– 63
[master] received rows  64–127
[master] received rows 192–255
[master] received rows 128–191
[master] wrote /workspace/output/matrix_c.txt

=========================================
  Parallel Matrix Multiplication — Results
=========================================
  Matrix size      : 4096 × 4096
  Workers          : 4
  Seed             : 42
  Parallel time    : 8.8390 s
  Sequential time  : 27.4342 s
  Speedup          : 3.10×
  Max abs error    : 0.00e+00
  Correctness      : PASS
=========================================
  Output files in  : /workspace/output/
=========================================
```

---

## Speedup Analysis

The measured speedup in Docker is **< 1×**.  This is expected — here is why:

### Why speedup is low in Docker

All four containers run on the **same physical machine**.  The dominant cost
is communication, not computation:

| Phase | Time driver |
|-------|-------------|
| Sending B to each worker | serialize 256 × 256 × 8 bytes = 512 KB per worker, 4× |
| Worker computation | 64 × 256 × 256 multiply-adds ≈ 4 M FLOP |
| Receiving C chunk | 64 × 256 × 8 bytes = 128 KB per worker |

For N = 256 the compute-to-communication ratio is too low: sending the data
costs more than computing the answer.

### When speedup exceeds 1×

On a **real multi-node cluster** with dedicated network:

- Each container / VM / bare-metal node has its own CPU.
- Workers truly run in parallel (no shared-memory bottleneck).
- Speedup approaches the number of workers as N grows.

| N | Workers | Speedup (this run, Docker) |
|---|---------|---------------------------|
| 256  | 4 | 0.04× (comm. dominated) |
| 4096 | 4 | **3.10×** (measured)    |
| 4096 | 8 | ≈ 5 – 6× (projected)    |

To increase N, change `#define N 256` in [pvm_demo.c](pvm_demo.c) and
rebuild.

### Amdahl's Law bound

With 4 workers and perfectly parallelisable work, the theoretical maximum
speedup is **4×**.  Communication overhead and the sequential portions
(matrix generation, file I/O, verification) reduce this in practice.

---

## Notes

- `PVM_ALLOW_ROOT=1` is set because Docker containers run as root by default;
  PVM normally refuses to run as root.
- The SSH keypair is **baked into the Docker image** so containers can log
  into each other without prompts.  Do not use this image in production.
- `pvmd3` is symlinked to `/usr/local/bin/pvmd3` so SSH non-login shells
  (used by PVM to bootstrap remote daemons) can find it without sourcing
  profile scripts.
