# f300-linux

*[Leggi in italiano](README.it.md)*

A small custom Linux that replaces Android in daily use on a very cheap Chinese
projector: label **F300**, Android model name **HY300**, chip **Rockchip RK3326**.

It started from a simple worry, "I don't want this thing on my home Wi-Fi", and a
full dump of the memory showed the worry was justified. Today the projector
switches on, boots Linux from its own memory, shows an HDMI input with sound, and
is managed over SSH.

> [!WARNING]
> This is a documented experiment on **one single unit**, not a ready-to-flash
> firmware. Projectors sold as HY300 or F300 contain different boards and even
> different chips (Allwinner H713 as well as Rockchip RK3326). Writing the wrong
> thing can brick yours. Read [Safety](docs/safety.md) before anything
> else: the lamp gets hot, and there is no sensor on it.

## What works

| Part | State |
|---|---|
| Boot from internal memory, normal and rescue systems | Works |
| Panel (1024×600) and lamp | Works |
| HDMI input from a PC, 720p and 1080p, about 59 frames per second | Works |
| HDMI audio at 44.1 and 48 kHz, built-in speaker | Works |
| Wi-Fi (2.4 and 5 GHz networks seen), SSH with key only | Works |
| Keystone correction, horizontal and vertical | Works, makes the chip run warmer |
| Hardware video decoding | 720p and 1080p up to 30 fps in tests; 1080p60 is too much |
| Films sent from the PC over Wi-Fi | Works: 1 and 2 frames skipped in two films. Source not here yet |
| Phone remote: volume, keystone, pause, skip | Works on the home Wi-Fi, no password. Source not here yet |
| Fan that stops by itself when idle | Works. Source not here yet |
| Focus | Manual ring, nothing to drive |
| HDMI from a Fire TV Stick | Signal received, but the picture was black and silent. Copy protection is the main suspect. This project does not bypass it |
| Removing Android | **Not done yet.** It no longer boots, but is still in memory |

## Hardware

| | |
|---|---|
| Label / Android model | F300 / HY300 |
| Chip | Rockchip RK3326, 4 cores |
| Memory | 1 GB RAM, 7.75 GB eMMC |
| Panel | 1024×600 |
| Ports | HDMI in, USB-A, headphones; no microSD slot |
| Controls | One button, one reset pinhole next to HDMI |
| USB ID in loader mode | `2207:330d` |
| Kernel in use | Vendor 4.19.232, not rebuilt by us |

**Check your chip first.** In Android, *Settings > About* shows the kernel: ours
said 4.19.232. The Allwinner H713 variants we found use 5.4.99, and for those
there is a separate project:
[allwinner-h713-linux](https://github.com/well0nez/allwinner-h713-linux).

## Using it

1. Power on and connect HDMI. Two tones mean a picture has arrived.
2. Press the button once: one tone, then 6 seconds to check that you can hear the
   fan, then three tones and the lamp. If you do not hear the fan, press again.
3. Press again to turn it off. Wait a minute before turning it on again.

Over SSH:

| Command | What it does |
|---|---|
| `stato` | Shows the current state |
| `volume 40` | Sets and saves the volume |
| `trapezio 8 5` | Keystone, horizontal and vertical |
| `trapezio via` | Turns keystone off |
| `altoparlante` | Wakes the speaker up if the sound disappears |

## Documentation

- [Safety](docs/safety.md): read this first
- [Daily use](docs/daily-use.md): films from the PC, phone remote, fan
- [Adjusting from a phone](docs/phone-adjustments.md): in development, simulation only
- [Updates over Wi-Fi](https://github.com/NarcoticGaMe/f300-linux/blob/claude/aggiornamenti-wifi/docs/wifi-updates.md): a design, simulation only, on its own branch
- [How we got there](docs/journey.md): the whole story, including the mistakes
- [What was inside Android](docs/android-findings.md)
- [Source code and building](docs/building.md): folders, what you must supply, order
- [Technical notes](docs/technical-notes.md): partitions, pins, registers
- [Components](docs/components.md): origins and licences

The programs are in [`linux/`](linux), with comments in Italian. They are one version
behind the projector: films, remote and fan control will be added in January 2027. The complete build
has not been repeated starting from this repository alone.

## What is not in this repository

No partition images, vendor kernel, drivers, firmware or Rockchip loaders: they
are not ours to redistribute. You have to take them from a dump of your own
projector. No keys, network names or passwords either.

## License

GPL-2.0-or-later, see [LICENSE](LICENSE). Some parts derive from U-Boot and
rkdeveloptool, which use the same license. You are free to use, change and share
this project; if you distribute a modified version, share its source too.

## Credits

A project by [NarcoticGaMe](https://github.com/NarcoticGaMe), with much of the
code and documentation written by Claude (Anthropic) and tested on the real
projector by its owner.
