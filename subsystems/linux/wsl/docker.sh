#!/bin/sh
# PROJECT:     RVW OS Linux subsystem
# LICENSE:     GPL-2.0-or-later (https://spdx.org/licenses/GPL-2.0-or-later)
# PURPOSE:     Install Docker in the Linux system and set it up for this kernel; wsl --install docker runs it
# COPYRIGHT:   Copyright 2026 RVW OS

set -e
export DEBIAN_FRONTEND=noninteractive
command -v dockerd >/dev/null || { apt-get update; apt-get install -y --no-install-recommends docker.io ca-certificates; }

# This kernel has no overlay file system, no bridges and no iptables yet: images are kept as plain folders and the containers
# use the network of the computer
mkdir -p /etc/docker
cat > /etc/docker/daemon.json <<EOF
{
  "storage-driver": "vfs",
  "bridge": "none",
  "iptables": false,
  "ip6tables": false,
  "ip-forward": false,
  "exec-opts": ["native.cgroupdriver=cgroupfs"]
}
EOF
user=$(sed -n 's/^default=//p' /etc/wsl.conf 2>/dev/null || true)
[ -z "$user" ] || usermod -aG docker "$user"
systemctl enable docker >/dev/null 2>&1 || true
systemctl reset-failed docker docker.socket >/dev/null 2>&1 || true
systemctl restart docker
docker version --format 'Docker {{.Server.Version}} is running.'
echo 'Try: docker run --rm --network host hello-world'
