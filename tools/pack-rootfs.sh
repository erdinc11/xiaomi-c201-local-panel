#!/usr/bin/env bash
# Builds the C201 ROOTFS squashfs image (0x150000 = 1,376,256 bytes).
#
# Requirements:
#   - A compatible C201 base rootfs tree (BASE_ROOTFS), e.g. /tmp/c201fw/rootfs
#   - mksquashfs, unsquashfs, install, sed, truncate, cmp (Linux)
#   - WPA_DIR containing the wpa_supplicant 2.11 and wpa_cli binaries
#   - src/ap.conf (copy ap.conf.example and change the passphrase)
#
# Usage:
#   BASE_ROOTFS=/tmp/c201fw/rootfs WPA_DIR=~/wpa_supplicant-2.11/wpa_supplicant \
#     ./tools/pack-rootfs.sh
set -euo pipefail
umask 077

SRC_DIR=${SRC_DIR:-"$(cd "$(dirname "$0")/../src" && pwd)"}
BASE_ROOTFS=${BASE_ROOTFS:-/tmp/c201fw/rootfs}
WPA_DIR=${WPA_DIR:-"$HOME/wpa_supplicant-2.11/wpa_supplicant"}
OUT_IMG=${OUT_IMG:-"$PWD/c201-rootfs.bin"}
MAX_SIZE=1376256

for cmd in mksquashfs unsquashfs install sed truncate cmp; do
  command -v "$cmd" >/dev/null || { echo "Missing tool: $cmd" >&2; exit 1; }
done
[ -d "$BASE_ROOTFS" ] || { echo "BASE_ROOTFS not found: $BASE_ROOTFS" >&2; exit 1; }
[ -f "$SRC_DIR/ap.conf" ] || { echo "src/ap.conf is missing. Run: cp src/ap.conf.example src/ap.conf" >&2; exit 1; }
for f in c201web motor panel.html net.sh pool dhcp.sh start.sh; do
  [ -f "$SRC_DIR/$f" ] || { echo "Missing source file: src/$f" >&2; exit 1; }
done
for f in wpa_supplicant wpa_cli; do
  [ -f "$WPA_DIR/$f" ] || { echo "Missing WPA binary: $WPA_DIR/$f" >&2; exit 1; }
done

WORK_DIR=$(mktemp -d)
trap 'rm -rf "$WORK_DIR"' EXIT
cp -a "$BASE_ROOTFS" "$WORK_DIR/root"
r="$WORK_DIR/root"

install -m755 "$SRC_DIR/c201web" "$r/bin/c201web"
install -m755 "$SRC_DIR/motor" "$r/bin/motor"
install -m755 "$SRC_DIR/net.sh" "$r/bin/c201net"
install -m644 "$SRC_DIR/panel.html" "$r/etc/panel.html"
install -m600 "$SRC_DIR/ap.conf" "$r/etc/c201-ap"
install -m644 "$SRC_DIR/pool" "$r/etc/c201-pool"
install -m755 "$SRC_DIR/dhcp.sh" "$r/etc/c201-dhcp"
install -m755 "$WPA_DIR/wpa_supplicant" "$r/usr/bin/wpa_supplicant"
install -m755 "$WPA_DIR/wpa_cli" "$r/usr/bin/wpa_cli"

# Voice pack is optional; without it announcements are silently disabled.
if [ -f "$SRC_DIR/ip.ulaw" ]; then
  install -m644 "$SRC_DIR/ip.ulaw" "$r/etc/ip.ulaw"
fi

# Replace the init script tail with our startup block.
sed -i '/^# Start all init scripts/,$d' "$r/etc/init.d/rcS"
cat "$SRC_DIR/start.sh" >> "$r/etc/init.d/rcS"
sed -i '/^ttyS0::respawn:/d' "$r/etc/inittab"
sh -n "$r/etc/init.d/rcS"

mksquashfs "$r" "$WORK_DIR/custom.sq" -comp xz -b 131072 -all-root \
  -noappend -no-progress -p 'dev/console c 622 0 0 5 1' \
  -e bin/hcidump bin/hciconfig bin/hcitool > "$WORK_DIR/build.log"

size=$(stat -c%s "$WORK_DIR/custom.sq")
echo "squashfs size: $size bytes (limit: $MAX_SIZE)"
if [ "$size" -gt "$MAX_SIZE" ]; then
  echo "Image is too large. Remove unnecessary files from the base tree." >&2
  exit 1
fi
truncate -s "$MAX_SIZE" "$WORK_DIR/custom.sq"

# Sanity checks
unsquashfs -cat "$WORK_DIR/custom.sq" bin/c201web | cmp - "$SRC_DIR/c201web"
unsquashfs -ll "$WORK_DIR/custom.sq" | grep -E 'dev/console|bin/c201web|bin/motor|bin/c201net|etc/panel.html|etc/c201-ap'

cp "$WORK_DIR/custom.sq" "$OUT_IMG"
sha256sum "$OUT_IMG"
echo "Output: $OUT_IMG"
