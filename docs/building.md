# Source code and building

> [!CAUTION]
> This is an **outline, not a recipe**. The complete build has never been repeated
> starting from this repository alone. Four programs (`guardia`, `hdmi`, `scelta`,
> `sentinella`) were rebuilt from these sources and came out identical to the
> installed ones. The packaging scripts check fingerprints and positions of our
> single unit and stop on any other. Leave those checks in place.

Comments and program names are in Italian. The folder layout is the one we worked
in, because the scripts use relative paths.

## Folders

| Folder | Contents |
|---|---|
| `linux/prova1/installa2/` | **The installed version.** `sorgenti/` programs, `extra/` commands, `costruisci.sh` and `impacchetta.py` to build, `aggiorna.sh` to update `recovery` over SSH and read it back |
| `linux/prova1/sorgenti/` | Shared base: RAM boot over USB, U-Boot patch and configuration, panel, video player |
| `linux/prova1/installa/` | First installation over USB (`recovery`, `backup`, `misc`) and Wi-Fi setup |
| `linux/prova1/simulazione/` | Whole-system tests in QEMU |
| `linux/strumenti/` | Emulators and disassembly helpers for single pieces |
| `linux/scaricati/` | Only our build scripts and options for third-party software |
| `domattina/partizioni.json` | Partition positions read from our unit |

### The programs that matter most

| Program | Job |
|---|---|
| `scelta-solo-linux.c` | First code to run: lamp off, fan on, choice between normal and rescue system |
| `guardia.c` | The only program that switches the lamp on |
| `sentinella-installata.c` | Independent lamp guard on the fourth core, outside Linux |
| `hdmi.c`, `trapezio.h`, `trap_neon.h` | HDMI picture and sound, keystone correction |
| `autonomo` | Everyday behaviour: button, tones, lost signal |
| `init-installato`, `servizi` | Startup, settings, firewall, SSH, Wi-Fi |
| `pannello.c` | Wakes the LCD panel up |

## What you have to supply

Versions, origins and licences are in [Components](components.md).

1. Put the project in `~/f300-linux`. Several shell scripts have that path written
   in them. The Python scripts also accept an `F300` variable.
2. From a dump of **your own** projector:
   - the partitions in `analisi/parti/`;
   - the kernel in `analisi/boot/kernel`;
   - the device tree in `analisi/dtbs/dtb-0.dtb`;
   - BL31 in `linux/prova1/sorgenti/bl31-originale/bl31.elf`;
   - Wi-Fi modules and firmware in `linux/prova1/img/per-il-pi/alp.tgz`.
3. Third-party software in `linux/scaricati/`, and the Rockchip loader in
   `loader-rk3326/`. Each script shows the exact folder it expects.
4. Your public SSH key in `chiave-ssh/proiettore.pub`.
5. Copy `linux/prova1/sorgenti/pi.esempio.sh` to `pi.sh` in the same folder and
   fill in the computer that has the USB cable. Git ignores `pi.sh`, so your
   address stays private.
6. The panel tables, below.

### Panel tables (`pannello.h`)

`pannello.c` needs a table of commands that comes from the vendor bootloader. We do
not include it. Two scripts extract it from your own copy, by running the
bootloader's panel code in an emulator on the PC (Python with `unicorn`):

```sh
cd ~/f300-linux/linux
python3 strumenti/emula_pannello.py 7003 > /tmp/type-a.txt
python3 strumenti/emula_pannello.py 1234 > /tmp/type-b.txt   # any other ID means type B
python3 prova1/sorgenti/genera_pannello.py /tmp/type-a.txt /tmp/type-b.txt \
  > prova1/sorgenti/pannello.h
```

The scripts contain addresses from our exact U-Boot. Check its fingerprint in the
[technical notes](technical-notes.md#fingerprints) first: with a different one the
result would be meaningless. We wrote these commands down from the scripts and have
not run them again since.

## Order

1. `linux/prova1/sorgenti/costruisci.sh`
2. `linux/prova1/installa2/costruisci.sh`
3. `linux/prova1/installa2/impacchetta.py`
4. **Try it in RAM first**, with `linux/prova1/sorgenti/passo.py`. Remove power and
   nothing has changed.
5. Write to the memory only with a complete, verified backup. Without `--si`, the
   install and update scripts only say what they would do.

## Known gaps and warnings

- `linux/prova1/installa/simula.sh` needs a fake `rkdeveloptool` (`finto_rk.py`)
  that is not in this repository.
- `linux/prova1/sorgenti/usb-rete.sh` opens a **shell with no password** on the USB
  cable. It belongs to the RAM tests. The installed version uses
  `installa2/sorgenti/usb-ssh.sh`, which has no such shell.
- **Do not publish a finished image.** It would contain the vendor's kernel and
  firmware.
- `RETE_DI_PROVA` in the scripts stands for an isolated test network.
