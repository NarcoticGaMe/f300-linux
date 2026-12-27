# Updates over Wi-Fi

> [!CAUTION]
> **Simulated only.** None of this has run on the projector yet. The first installation
> replaces the start of `recovery` once more, so it needs a verified backup, the USB
> cable and the pinhole within reach.

Code: `linux/prova1/ota/`. The aim: update from the PC with no cable, and never end up
with a projector that does not start because of a bad or interrupted update.

## How it works

The part that boots never changes over Wi-Fi. `recovery` (96 MiB) is split like this:

| From | Size | Contents | Written by updates |
|---|---|---|---|
| 0 MiB | 40 MiB | **Base**: boot chooser, U-Boot, kernel, rescue Linux, `ota` | never |
| 40 MiB | 2 × 4 KiB | State, in two copies (second at 40.5 MiB) | yes, one copy at a time |
| 41 MiB | 27 MiB | Slot A: a signed system | yes, when not in use |
| 68 MiB | 27 MiB | Slot B: a signed system | yes, when not in use |

1. The base starts, `ota` picks a slot, checks signature and contents, and opens it in RAM.
2. An update goes to the slot **not in use**, is read back, and only then becomes the next to start.
3. A new version gets **one** try. After two good minutes in a row (lamp guard, SSH and
   the everyday program alive) it confirms itself.
4. If it does not, the next start goes back to the previous version. If both slots are
   damaged, the rescue Linux starts.

The kernel, U-Boot, lamp guard on the fourth core and rescue system are in the base:
changing those still needs a full `recovery` write.

## Safety

- Packages are signed with Ed25519 ([Monocypher](components.md) checks them on the
  projector, OpenSSL signs on the PC). The private key stays on the PC in
  `~/.config/f300/aggiornamenti.pem`. **Keep a copy**: without it, updating needs the cable again.
- They travel over the existing SSH, which accepts one key. There is no new open port, and
  the phone page cannot install anything.
- Nothing is written unless the lamp guard says the lamp is off. If it is turned on halfway, writing stops.
- `ota` refuses to write outside the slots and the state, and stops if `recovery` is not where we expect it.

## Use

```sh
linux/prova1/ota/costruisci.sh --solo-pacco   # build and sign a package
linux/prova1/ota/aggiorna-wifi.sh manda       # send, ask, write, ask, restart
linux/prova1/ota/aggiorna-wifi.sh stato       # what is installed
linux/prova1/ota/aggiorna-wifi.sh torna       # go back by hand
```

After a restart leave the power on for two and a half minutes. Unplugging earlier is
harmless, but the projector goes back to the previous version.

## If something goes wrong

1. Remove power and plug it back in: the previous version returns.
2. Hold the button while powering on: rescue Linux, reachable over SSH.
3. Beepberry, cable and pinhole: write back `recovery-vecchio.bin`.

## What was tested

| Test | Result |
|---|---|
| `prove/banco.py`: 2,712 checks on a fake partition | Power cut at every 4 KiB of every write, forged or damaged packages, damaged slots and state: always a good version, or rescue when none is left |
| `prove/sistema.py`: whole cycle in QEMU with the real base script | Update, self-confirmation, crash, version without SSH, manual return, 12 power cuts while installing |
| `prove/pacchetto.py`: build with fake kernel and system, then the PC command | Layout, rescue switch, refusal without confirmation |

Not covered: the real kernel, the internal memory, the vendor bootloader and timing. The
base has about 26 seconds before the lamp guard restarts the chip; on the emulator it
needed 3.

## First tests on the projector

1. **No writing.** Copy `ota` and a package to `/tmp`; `ota verifica` measures how long the check takes.
2. **In RAM**, with the pinhole: the base must reach the rescue Linux, since the slots do not exist yet.
3. **Write the base and the first package**, after the owner's explicit approval, then start twice.
4. **Update** over Wi-Fi to an identical package with another name.
5. **Force a return**: unplug one minute after an update, and check that the previous version starts.
