# Technical notes

RK3326, board "863 lp3 v10", kernel 4.19.232. Values come from a single unit.
"Measured" means tried on the real projector; the rest comes from the device tree or
from code.

## Partitions

Sectors of 512 bytes.

| Name | Start | Sectors | Use in this project |
|---|---|---|---|
| (boot area) | 0 | 8192 | GPT, idbloader at 64, vendor storage at 7168: **never touch** |
| security | 8192 | 8192 | never touch |
| uboot | 16384 | 8192 | vendor U-Boot, stays |
| trust | 24576 | 8192 | BL31/OP-TEE, stays |
| misc | 32768 | 8192 | "boot-recovery": starts `recovery` |
| dtbo, vbmeta | 40960, 49152 | 8192, 2048 | stay |
| boot | 51200 | 101451 | Android |
| recovery | 152651 | 196608 | **our Linux** |
| backup | 349259 | 786432 | ext4 with settings and SSH key |
| cache, metadata | 1135691, 1922123 | 786432, 32768 | Android |
| baseparameter | 1954891 | 2048 | stays |
| zoom, logo | 1956939, 2059339 | 102400, 32768 | Android |
| super | 2092107 | 4915200 | Android (system, vendor, product, odm) |
| userdata | 7007307 | 8133493 | Android data |

## Pins

The number in brackets is the sysfs one.

| What | Pin | Active |
|---|---|---|
| Lamp | GPIO0_A4 (4) | high; only on or off |
| Fan | GPIO0_C1 (17) | high (measured); no speed sensor |
| Amplifier | GPIO3_C4 (116) | high (measured) |
| Panel: enable, reset | GPIO0_A5 (5), GPIO3_C0 (112) | low, low |
| Panel: cs, sdi, scl | GPIO3_B3, B4, B7 (107, 108, 111) | 3-wire SPI in software |
| The only button | SARADC channel 2 | value near 0 |

## Boot

1. ROM, idbloader and vendor U-Boot. `misc` says "boot-recovery", so it loads
   `recovery`.
2. `scelta`: lamp off, fan on, reads the button and the count of failed boots, arms
   the watchdog.
3. Our U-Boot (loaded at 0x02800000) starts the lamp guard on the fourth core at
   0x30100000 (PSCI CPU_ON) and opens the FIT image at 0x0a000000.
4. Vendor kernel with `nr_cpus=3`, and our system in RAM.

Button held at power-on, or two failed boots: rescue Linux.

## Registers

| Address | Use |
|---|---|
| 0xff010200 | restart flag; `0xef08a53c` means go back to Maskrom |
| 0xff040000, +4 | GPIO0: values and directions |
| 0xff131000, 0xff132000 | GIC-400: distributor and CPU interface |
| 0xff1e0000, +4, +0xc | watchdog: control (0x1d = 256-cycle pulse), timeout, feed with 0x76 |
| 0xff280020 | temperature sensor |
| 0xff288000 | SARADC (button) |
| 0xff2b00c0, 0xff2b032c | full reset type, watchdog reset |
| 0xff300008, 0xff300804 | USB dwc2: DMA, soft disconnect |

## Maskrom and Linux in RAM

- Loader: pinhole button plus power, USB cable. `rkdeveloptool rd 3` moves to
  Maskrom; `rkdeveloptool db FILE` loads into RAM.
- `db` accepted a 19 MB second stage: SPL, U-Boot, kernel and system together.
- **The second stage runs inside the ROM's USB interrupt**, which stays active in the
  GIC. Linux then gets no timer interrupts and stops. The GIC has to be cleaned up in
  the SPL (`f300_gic` in the U-Boot patch).
- The ROM's USB DMA must also be stopped before reusing low RAM.
- With no serial port, USB disconnects work as a signal. `lettore.c` even transmits
  the kernel log left in RAM that way.
- The vendor and rkbin loaders read only the first 32 MB. That is a check in the USB
  loader, not a limit of the memory.

## Device tree changes

Made with `fdtput` by the two `costruisci.sh` scripts:

- hardware watchdog on; internal memory on only in the installed version (which also
  needs its pins);
- `wireless-wlan/bl_en_gpio` moved: that driver was switching the lamp on;
- `rk-headset` off: with loud sound it seemed to believe headphones were inserted,
  and turned the amplifier off;
- random generator and `crypto` off (they blocked the bus, with the secure zone);
- panel: the kernel leaves reset and SPI alone, and `pannello.c` starts it;
- reserved areas for the log (ramoops, 0x30000000) and for the lamp guard
  (0x30100000).

## HDMI, sound, Wi-Fi

- RK628F: until it locks, it reports a bogus 640×480. Starting capture on that blocks
  the image processor, so wait for stable timings.
- The factory EDID offers 4K at 60 Hz. We load our own, 720p60.
- HDMI sound arrives at the real rate of the source (44.1 or 48 kHz). `hdmi.c`
  measures it and resamples.
- Wi-Fi is a Seekwave SWT6621S (SDIO 1ffe:6621), modules `skw_sdio_lite.ko` and
  `skw6316.ko`. It sleeps without traffic: replies to broadcast requests were 24%,
  and 96% with 5 pings per second.
- LVDS panel, 1024×600. Keystone correction takes about 12 ms per picture at 1 GHz.

## Fingerprints

To recognise the same firmware version: sha256 of the whole partition.

| Partition | sha256 |
|---|---|
| uboot | `bc5bd14062c3a7192bee4929cbbfdf357863c4f62a7d35eecfebf3d4070087f4` |
| trust | `cec60518762918ccc150f814cfa03256b6dadc436b70474102bddf17ff48b71b` |
| boot | `68d0df86364eff8fde9be0c5b081d6898c9745d0436d324b05440741c471f727` |
| recovery | `4503ff7651b842e33d6ec14604865561340764ce98d20d18dc30eb83080c2229` |

U-Boot: commit `5508406582f6f7120dce0c4b3059819a41788db2` of u-boot/u-boot, plus our
patch. The installed version only changes
`CONFIG_BOOTCOMMAND="bootm 0x0a000000; reset"`; the RAM test version copies
`0x01800000` bytes instead of `0x00d00000`.
