# UART, U-Boot and SD-less firmware updates

This document covers the UART connection, U-Boot commands and ROOTFS updates on the C201.

> **Back up first:** Take a backup of the original 16 MB SPI flash and store it somewhere safe before any write operation. A wrong image can leave the camera unbootable. The kernel is RSA2048-signed; do not modify kernel partitions. All work must be done on your own device.

## 1. Pinout

The UART pads are on the back of the main board. Board: `C201-MAIN-01A-2` / `028005031` (SigmaStar SSC372, SC2336P, ATBM6062).

![UART pinout](../assets/diagrams/uart-pinout.png)

| Board back pad | USB-TTL adapter | Direction |
|:---:|:---:|:---|
| **GND** (top pad) | GND | Common ground |
| **TX** (middle pad) | RXD | Camera → computer |
| **RX** (bottom pad) | TXD | Computer → camera |

- **Baud:** 115200 · **8N1** · no flow control
- **Level:** 3.3V TTL. The adapter must be set to 3.3V; do not use 5V TTL.
- **Do not connect VCC.** Power the camera with its own adapter.
- TX and RX are crossed: camera TX goes to adapter RXD, camera RX goes to adapter TXD.
- GND is common on both sides.

### Adapter tips

On Linux the port is usually `/dev/ttyUSB0`:

```sh
ls -l /dev/ttyUSB0
python3 -m pip install pyserial
```

PL2303 adapters occasionally stall. Find the relevant USB port and rebind the driver:

```sh
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/unbind
sleep 1
echo 1-5:1.0 | sudo tee /sys/bus/usb/drivers/pl2303/bind
```

The path may differ on your system (use `lsusb -t`). If the user cannot access the serial port, add them to the `dialout` or `uucp` group or use `sudo`.

## 2. Entering U-Boot

The camera runs U-Boot 2021.10 (`jenkins-c201-25`). Because `bootdelay=0`, you must send `Enter` continuously during boot:

1. Connect the USB-TTL adapter and open a serial terminal (115200 8N1).
2. Power-cycle the camera (unplug and plug its power adapter).
3. Send `Enter` (`\r`) continuously while the boot messages pass.
4. When you see `moshontek #`, U-Boot is ready.

Automatic capture with Python:

```python
import serial, time
s = serial.Serial('/dev/ttyUSB0', 115200, timeout=0.01)
end = time.time() + 30
buf = b''
while time.time() < end:
    s.write(b'\r')
    buf += s.read(4096)
    if b'moshontek # ' in buf:
        print('U-Boot ready')
        break
```

For manual commands use `screen /dev/ttyUSB0 115200` or `picocom -b 115200 /dev/ttyUSB0`. To quit `screen`, press `Ctrl-A` then `k`.

> On the Linux side, `/dev` only contains `/dev/console` and `ttyS0` is not available. UART is therefore used for **U-Boot firmware updates**, not for a Linux shell.

## 3. Flash partition table

16 MB SPI flash (Puya) partitions:

| Partition | Start | End | Size |
|---|---:|---:|---:|
| BOOT | `0x000000` | `0x050000` | `0x50000` |
| ROOTFS | `0x050000` | `0x1a0000` | **`0x150000`** (1,376,256 bytes) |
| A_KERNEL | `0x1a0000` | `0x350000` | `0x1b0000` |
| A_USRFS | `0x350000` | `0x880000` | `0x530000` |
| B_KERNEL | `0x880000` | `0xa30000` | `0x1b0000` |
| B_USRFS | `0xa30000` | `0xf60000` | `0x530000` |
| DATA | `0xf60000` | `0xfb0000` | `0x50000` |
| SOUND | `0xfb0000` | `0xff0000` | `0x40000` |
| FACTORY | `0xff0000` | `0x1000000` | `0x10000` |

This project updates the **ROOTFS** partition. Kernel partitions are RSA-signed and are not modified. ROOTFS is squashfs (xz, 131072-byte blocks, `/etc/init.d/init.d -> /mnt/usr/etc/init.d`).

## 4. Backup and verification commands

In U-Boot you can read SPI flash into RAM and verify it with CRC:

```text
sf probe 0
sf read 0x22000000 0x0 0x1000000
crc32 0x22000000 0x1000000
```

If you use an SD card, write it to the root of a FAT32 card:

```text
fatwrite mmc 0:1 0x22000000 c201_flash_orig.bin 0x1000000
```

Without an SD card, take the backup as a UART dump or keep it in RAM and verify it. Do not put the original full flash backup or device keys in this repository.

Read ROOTFS with:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
```

The resulting CRC must match the CRC32 of the `--old` image you intend to patch.

## 5. SD-less updates: squashfs block patching

Because the camera boots immediately with bootdelay=0, sending the whole 1.31 MB image byte-by-byte over serial is slow. Instead, only the changed compressed squashfs blocks are patched:

1. Build the new ROOTFS image (`c201-rootfs.bin`, exactly **1,376,256 bytes**).
2. Squashfs xz blocks have a fixed uncompressed size (131072 bytes). When a block containing a changed file is recompressed, harmless padding (ELF compiler note or a C string tail) keeps the compressed size the same.
3. The difference between old and new images is then only a few hundred 32-bit words.
4. U-Boot reads the current ROOTFS into RAM, writes the differing words with `mw`, verifies the new CRC, erases/writes/reads back the partition.

### Automated installer

`tools/flash_rootfs_uart.py` handles the whole flow:

```sh
python3 tools/flash_rootfs_uart.py \
  --port /dev/ttyUSB0 \
  --old old-rootfs.bin \
  --new new-rootfs.bin \
  --health-url http://192.168.1.6/state
```

Steps:

1. Start the script. After "waiting for reboot / U-Boot..." power-cycle the camera.
2. The script sees the boot messages, starts sending Enter and captures the `moshontek #` prompt. Add `--assume-uboot` if the camera is already at U-Boot.
3. It reads the existing ROOTFS from flash and compares it with the `--old` CRC; on mismatch it stops **without writing anything**.
4. It writes differing words in groups of four with `mw`; on failure it reduces the chunk size and retries.
5. It verifies the new RAM image CRC, runs `sf erase 0x50000 0x150000`, `sf write 0x22000000 0x50000 0x150000`, `sf read 0x23000000 0x50000 0x150000` and checks the CRC again.
6. It sends `reset`. With `--health-url` it waits until `/state` contains `"motor":1`.

Do not interrupt camera power during flashing. If the process is interrupted, U-Boot can always be captured again at boot and the ROOTFS partition can be rewritten.

### Manual U-Boot commands

If you prefer doing the same work by hand:

```text
sf probe 0
sf read 0x22000000 0x50000 0x150000
crc32 0x22000000 0x150000
# old CRC is shown; example diff word:
# mw 0x2202f8f0 0x12345678
crc32 0x22000000 0x150000
sf erase 0x50000 0x150000
sf write 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

- `mw` addresses are `0x22000000 + offset inside ROOTFS`.
- After writing, both the RAM CRC and the readback flash CRC must equal the new image CRC.
- `sf erase`/`sf write` can take several seconds; wait for the U-Boot prompt.
- Line endings must be `\r` (a serial terminal handles this). If the command echo gets corrupted, send `Ctrl-C` or `\x15` and capture the prompt again.

## 6. Alternative: full ROOTFS write with an SD card

If a FAT32 SD card is available while the camera is running, writing the full image is easier:

1. Put the 1,376,256-byte image at the root of a FAT32 card as `c201-rootfs.bin`.
2. Insert the card, catch U-Boot.
3. Run:

```text
mmc rescan
fatload mmc 0:1 0x22000000 c201-rootfs.bin
crc32 0x22000000 0x150000
sf probe 0
sf update 0x22000000 0x50000 0x150000
sf read 0x23000000 0x50000 0x150000
crc32 0x23000000 0x150000
reset
```

`sf update` performs erase and write together. Check the byte count and CRC after `fatload`. The daily development flow does not need an SD card; the card is only a convenient alternative.

## 7. Post-install check

After the camera boots, `/state` should respond at the panel address:

```sh
curl -s http://CAMERA_IP/state
curl -s http://CAMERA_IP/frame.jpg -o frame.jpg
file frame.jpg
```

- `motor: 1` → `/bin/motor` is running and connected to the camera hardware.
- `samples` and `frames` increase → audio and JPEG capture are active.
- `h` → active resolution height (360/540/720/1080).
- `mode` → 0 day, 1 night, 2 auto.

If the camera does not boot or no stream arrives, open a new U-Boot session and return to a known good ROOTFS image using the same method. If you have the original 16 MB flash backup, you can restore all partitions, but that erases all data including the Wi-Fi configuration.
