#!/bin/sh
# Links motor.c against the camera's uClibc + libdevice_hal symbols.
# Requirements: Zig (python -m ziglang), arm-linux-gnueabihf-ld and the
# libdevice_hal.so / libc.so.0 files extracted from the original camera firmware.
set -eu
HW_DIR=${HW_DIR:-/tmp/c201hw}
python -m ziglang cc -target arm-linux-gnueabihf -mcpu=cortex_a7 \
  -fno-stack-protector -fno-unwind-tables -fno-asynchronous-unwind-tables \
  -fno-pie -ffreestanding -Os -c motor.c -o motor.o
arm-linux-gnueabihf-ld --allow-shlib-undefined -s --export-dynamic \
  --dynamic-linker /lib/ld-uClibc.so.0 -o motor motor.o \
  "$HW_DIR/libdevice_hal.so" "$HW_DIR/libc.so.0"
