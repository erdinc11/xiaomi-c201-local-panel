#!/bin/sh
set -eu
python -m ziglang cc -target arm-linux-musleabihf -mcpu=cortex_a7 -Oz -static -s -ffunction-sections -fdata-sections -Wl,--gc-sections web.c mi.c -lm -pthread -o c201web
