# syntax=docker/dockerfile:1
# PVM 3.4.6 — Parallel Matrix Multiplication
#
# Single-container:
#   docker build -t pvm346 .
#   docker run --rm pvm346 bash -lc "/workspace/run.sh"
#
# Multi-container cluster:
#   docker compose up --abort-on-container-exit

FROM ubuntu:20.04

ENV DEBIAN_FRONTEND=noninteractive \
    PVM_ROOT=/opt/pvm3 \
    PVM_ALLOW_ROOT=1

# ── system packages ──────────────────────────────────────────────────
RUN apt-get update \
 && apt-get install -y --no-install-recommends \
    build-essential g++ gcc wget tcsh m4 \
    libtirpc-dev rpcbind ca-certificates \
    openssh-server openssh-client \
 && rm -rf /var/lib/apt/lists/*

# ── download & extract PVM 3.4.6 ─────────────────────────────────────
WORKDIR /opt
RUN wget -q http://www.netlib.org/pvm3/pvm3.4.6.tgz \
 && rm -rf /opt/pvm_src "$PVM_ROOT" \
 && mkdir -p /opt/pvm_src \
 && tar -xzf pvm3.4.6.tgz -C /opt/pvm_src \
 && rm pvm3.4.6.tgz \
 && if   [ -f /opt/pvm_src/lib/pvmgetarch ];         then mv /opt/pvm_src            "$PVM_ROOT"; \
    elif [ -f /opt/pvm_src/pvm3/lib/pvmgetarch ];     then mv /opt/pvm_src/pvm3      "$PVM_ROOT"; \
    elif [ -f /opt/pvm_src/pvm3.4.6/lib/pvmgetarch ]; then mv /opt/pvm_src/pvm3.4.6 "$PVM_ROOT"; \
    else echo "ERROR: PVM source layout not recognized" && exit 1; fi

# libtirpc compatibility shim (legacy RPC headers)
RUN [ -e /usr/include/rpc ] || ln -s /usr/include/tirpc/rpc /usr/include/rpc

# ── patch pvmgetarch for aarch64 (not recognised by 2009 PVM release) ─
RUN sed -i '/Linux,arm\* )/a \\tLinux,aarch64 )         ARCH=LINUXARM ;;' \
        $PVM_ROOT/lib/pvmgetarch \
 && PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch) \
 && echo "Detected PVM_ARCH=$PVM_ARCH" \
 && if [ ! -f $PVM_ROOT/conf/${PVM_ARCH}.def ]; then \
      cp $PVM_ROOT/conf/LINUX.def $PVM_ROOT/conf/${PVM_ARCH}.def; \
      echo "Created ${PVM_ARCH}.def from LINUX.def"; \
    fi

# ── build PVM ────────────────────────────────────────────────────────
RUN export CFLAGS="-I/usr/include/tirpc" \
        CPPFLAGS="-I/usr/include/tirpc" \
        LDFLAGS="-ltirpc" \
        LIBS="-ltirpc" \
 && cd $PVM_ROOT \
 && make

# ── PVM environment for interactive and SSH shells ────────────────────
RUN printf '%s\n' \
  'export PVM_ROOT=/opt/pvm3' \
  'export PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch)' \
  'export CPATH=$PVM_ROOT/include:$CPATH' \
  'export PATH=$PATH:$PVM_ROOT/lib:$PVM_ROOT/lib/$PVM_ARCH:$PVM_ROOT/bin/$PVM_ARCH' \
  'export PVM_ALLOW_ROOT=1' \
  'export PVM_RSH=/usr/local/bin/pvm_ssh' \
  > /etc/profile.d/pvm.sh \
 && printf '%s\n' \
  'PVM_ROOT=/opt/pvm3' \
  'PVM_ALLOW_ROOT=1' \
  >> /etc/environment

# ── SSH setup (needed for multi-host PVM) ────────────────────────────
# Generate SSH host keys and a shared root keypair (same key in every
# container so each node can SSH to any other without password prompts).
RUN ssh-keygen -A \
 && mkdir -p /root/.ssh \
 && ssh-keygen -t rsa -b 2048 -f /root/.ssh/id_rsa -N "" \
 && cp /root/.ssh/id_rsa.pub /root/.ssh/authorized_keys \
 && chmod 700 /root/.ssh \
 && chmod 600 /root/.ssh/authorized_keys /root/.ssh/id_rsa \
 && sed -i \
      -e 's/^#*PermitRootLogin.*/PermitRootLogin yes/' \
      -e 's/^UsePAM yes/UsePAM no/' \
      /etc/ssh/sshd_config \
 && mkdir -p /var/run/sshd

# Thin SSH wrapper — PVM calls $PVM_RSH instead of rsh
RUN printf '#!/bin/sh\nexec ssh -o StrictHostKeyChecking=no -o BatchMode=yes "$@"\n' \
    > /usr/local/bin/pvm_ssh \
 && chmod +x /usr/local/bin/pvm_ssh

# Symlink PVM binaries into system PATH (needed for SSH non-login sessions)
RUN PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch) \
 && ln -sf $PVM_ROOT/lib/$PVM_ARCH/pvmd3 /usr/local/bin/pvmd3 \
 && ln -sf $PVM_ROOT/bin/$PVM_ARCH/pvm   /usr/local/bin/pvm

# ── copy, compile and install our demo ───────────────────────────────
WORKDIR /workspace
COPY pvm_demo.c Makefile run.sh start_node.sh run_cluster.sh ./
RUN chmod +x run.sh start_node.sh run_cluster.sh \
 && PVM_ARCH=$($PVM_ROOT/lib/pvmgetarch) \
 && gcc -Wall -O2 \
        -I$PVM_ROOT/include -I/usr/include/tirpc \
        pvm_demo.c -o pvm_demo \
        -L$PVM_ROOT/lib/$PVM_ARCH -lpvm3 -ltirpc -lm \
 && cp pvm_demo $PVM_ROOT/bin/$PVM_ARCH/pvm_demo \
 && ln -sf $PVM_ROOT/bin/$PVM_ARCH/pvm_demo /usr/local/bin/pvm_demo \
 && echo "pvm_demo installed to $PVM_ROOT/bin/$PVM_ARCH/"

CMD ["/bin/bash", "-l"]
