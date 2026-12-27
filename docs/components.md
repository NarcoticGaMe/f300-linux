# Components and where they come from

## Files in this repository

Everything was written for this project, with the help of Claude, except the files
below. The C programs include Linux user-space headers (uapi), whose licence note
allows that without extending the GPL to the program.

| File | Origin |
|---|---|
| `linux/prova1/sorgenti/uboot-modifiche.patch` | Derived from **U-Boot** (GPL-2.0+): `mach-rockchip/{Kconfig,board.c,spl-boot-order.c,spl.c}` |
| `linux/prova1/sorgenti/f300_defconfig` | Derived from **U-Boot** (GPL-2.0+), PX30/RK3326 configurations |
| `linux/prova1/sorgenti/rk3326-f300-u-boot.dtsi` | Derived from **U-Boot** (GPL-2.0+), includes `px30-u-boot.dtsi` |
| `linux/prova1/sorgenti/rk3326-f300.dts` | Ours, in Linux/U-Boot style. GPL-2.0+ OR MIT, as the file says |
| `linux/prova1/sorgenti/{unisci,impacchetta}.py`, `linux/prova1/installa/impacchetta.py`, `linux/prova1/installa2/impacchetta.py`, `linux/strumenti/estrai472.py` | Ours, but the package format, public RC4 key and CRC come from **rkdeveloptool** (GPL-2.0+) |
| `linux/prova1/sorgenti/pannello.c` | Ours, but repeats the order and timing of the **vendor U-Boot**, observed in an emulator |
| `linux/prova1/sorgenti/cinema.c` | Ours. It links to FFmpeg, so the **compiled program** is GPL-3.0+ |
| `linux/prova1/sorgenti/schermo.c` | Ours. To compile, it needs `video_font_8x16.h` from the kernel or U-Boot (GPL), not included |
| `domattina/partizioni.json` | Data: positions read from our unit |
| `linux/prova1/ota/terzi/monocypher/` | **Monocypher 4.0.2**, unchanged, from [its repository](https://github.com/LoupVaillant/Monocypher). BSD-2-Clause or CC0-1.0, licence alongside |

**How this was checked:** lines of 28 characters or more were compared with U-Boot
(Rockchip parts, drivers, tools), FFmpeg, MPP, libdrm, Dropbear and rkdeveloptool.
Only the files listed as derived matched, apart from common lines. The full Linux
kernel was not compared, and this is not a legal review.

**Left out on purpose:** `pannello.h`, a table of panel commands taken from the
vendor's bootloader, whose source is not public. See
[how to extract it from your own copy](building.md#panel-tables-pannelloh).

## Licence

The whole repository is **GPL-2.0-or-later**, which fits every line of the table
above. The U-Boot patch could not have been anything else.

## Needed, but not included

| Component | Version used | Origin | Licence |
|---|---|---|---|
| Vendor kernel | 4.19.232 | `boot` partition of your projector | GPL-2.0; we found no published source |
| Wi-Fi modules `skw_sdio_lite.ko`, `skw6316.ko` | 1.0.0 | `vendor` partition | They declare "GPL v2"; source of this version not found |
| Wi-Fi firmware `SWT6621S_*` | | `vendor` partition | Proprietary, not redistributable |
| Original device tree | | `boot` partition | GPL, like the kernel |
| BL31 | | `trust` partition, or rkbin | Rockchip binary |
| RAM setup and USB loader | rk3326 ddr 2.07, loader 2.07.135 | [rkbin](https://github.com/rockchip-linux/rkbin) `3e288fe8` | Rockchip licence |
| U-Boot | `55084065` | [u-boot](https://github.com/u-boot/u-boot) | GPL-2.0+ |
| rkdeveloptool | `304f0737` | [rkdeveloptool](https://github.com/rockchip-linux/rkdeveloptool) | GPL-2.0+ |
| BusyBox | 1.38.0-r13 | Alpine 3.25 | GPL-2.0-only |
| Dropbear | 2026.95 | [dropbear](https://matt.ucc.asn.au/dropbear/dropbear.html) | MIT and similar |
| wpa_supplicant, iw | 2.12.2, 6.17 | Alpine 3.25 | BSD-3-Clause, ISC |
| iptables-legacy | 1.8.13 | Alpine 3.25 | GPL-2.0-or-later |
| musl, OpenSSL, libnl3, dbus-libs, pcsc-lite-libs | | Alpine 3.25 | MIT, Apache-2.0, LGPL-2.1+, AFL-2.1/GPL-2.0+, BSD |
| libdrm | | [libdrm](https://gitlab.freedesktop.org/mesa/drm) | MIT |
| FFmpeg with rkmpp (video player only) | `9f4b3ed3` | [ffmpeg-rockchip](https://github.com/nyanmisaka/ffmpeg-rockchip) | GPL-3.0+ as built here |
| MPP (video player only) | `437bfbeb` | [mpp](https://github.com/nyanmisaka/mpp) | Apache-2.0 / MIT |
| Compilers | gcc 14.2.0 nolibc; Bootlin musl 2025.08-1 | kernel.org, [Bootlin](https://toolchains.bootlin.com/) | GPL |
