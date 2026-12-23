#!/usr/bin/env bash
set -euo pipefail
cd "$(dirname "$(readlink -f "$0")")"

(cd libcamera && makepkg -sfi --cleanbuild --needed --noconfirm)

if systemctl is-enabled -q v4l2-relayd 2>/dev/null; then
	sudo systemctl disable --now v4l2-relayd
fi
lsmod | grep -q '^v4l2loopback ' && { sudo modprobe -r v4l2loopback || echo "v4l2loopback busy: it goes away at next boot"; }

systemctl --user restart wireplumber pipewire pipewire-pulse

cam -l 2>/dev/null | grep -A9 '^Available cameras'
wpctl status | sed -n '/^Video/,/^Settings/p' | grep -E 'Sources|\[libcamera\]|Camera'
