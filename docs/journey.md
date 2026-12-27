# How we got there

Three days, from 24 to 26 December 2026, with an Arch Linux PC, a Raspberry Pi
Zero 2 W inside a Beepberry, and one USB cable with a wire cut.

## 1. Wrong chip

The first guess was Allwinner H713, because an existing Linux project supports
projectors with the same names. The *About* screen said kernel 4.19.232, which did
not fit. Holding the reset pinhole while plugging in the power made the projector
appear on USB as `2207:330d`: Rockchip. Lesson: identify the chip before
downloading any firmware.

## 2. Reading the whole memory

The vendor loader only allows reading the first 32 MB. USB debugging and "Internet
Adb" were dead ends: the switches exist in the menu, but the lines that should
start the network service are disabled, and the USB port stays in host mode while
Android runs.

What worked:

1. Enter loader mode with the pinhole.
2. Ask the loader to restart in the chip's own recovery mode (Maskrom) with
   `rkdeveloptool rd 3`.
3. Load a temporary loader **into RAM** with `rkdeveloptool db`. The official one
   has the same 32 MB limit, so we changed the one instruction that sets it.
4. Read all 7.75 GB in 116 blocks, check them, and keep two copies.

Nothing is written to the projector in any of these steps.

## 3. A cleaned Android

The dump showed several unwanted components ([details](android-findings.md)). We
removed them and wrote a cleaned system. It seemed stuck in a boot loop, but the
next morning it started: the likely explanation is a very slow first boot. It
worked, but Linux was more interesting.

## 4. Linux in RAM

Every experiment ran from RAM, so removing power always brought Android back.

| Symptom | Cause |
|---|---|
| Our code did not start at all | The "stay in Maskrom" flag left by `rd 3` was still set, and our program obeyed it. Clear it first |
| Kernel stuck while starting the other cores | Not the cores: the boot ROM left a USB interrupt open, and that stopped the timers |
| Watchdog late or silent | The reset pulse was so short that the chip sometimes missed it |
| Lamp on, wall almost black | The panel was asleep. The original bootloader wakes it up with a command sequence that a RAM boot skips |
| Freeze when the HDMI source is connected | The receiver needs about 10 seconds to lock, and we trusted a bogus 640×480 reading in the meantime |
| Sound disappears at high volume | Most likely the projector believed headphones were plugged in and muted the speaker. We inferred this from the kernel code and the symptoms, and never caught it in the act |
| Choppy sound | The PC was sending 44.1 kHz and we were playing it at 48 kHz |
| HDMI drops while the lamp is on | Unconfirmed. It happened 2 times out of 2 with the laptop charger plugged in, and not on battery |
| Wi-Fi answers slowly or not at all | Pauses when idle. A small constant flow of traffic to the router raised replies from 24% to 96% |

## 5. Living in the projector

Linux is installed in the `recovery` partition, with a normal and a rescue system.
The previously empty `backup` partition holds the settings, and `misc` tells the
bootloader to start Linux. The bootloader itself is untouched, and so is Android's
data, although Android no longer boots.

> [!IMPORTANT]
> If Android ever starts, it checks `recovery` and restores the original one, which
> **erases Linux**.

The first write was interrupted because the Raspberry Pi restarted, for reasons we
never found. We resumed in small pieces, reading each one back to check it.

If everything fails, the pinhole and the USB cable still work, because Maskrom is
part of the chip.

## 6. The first evening of films

On 26 December, after a first film over HDMI, two more films came from the PC over
Wi-Fi. That evening's version added films, keystone on films, a quieter fan and a phone
remote. We tried it in RAM first, then wrote it to `recovery` and read it back. It
started from memory 2 times out of 2.

Three things worth remembering:

- **A fan that stops can mean anything.** In the first test it went quiet earlier than
  expected and seemed to pass. In fact our own check had stopped the program from
  loading. The real test came later, on time.
- **The refused lamp was a success.** The HDMI cable moved during the 6-second wait, and
  the lamp stayed off.
- **Unexplained:** for part of the evening the PC could not reach the projector over
  Wi-Fi, and then it could again. We do not know why.

## Next

- Signed updates over Wi-Fi, so the pinhole is only for emergencies.
- Remove Android and free about 7.2 GB.
- Use that space for a base that is easier to update. Not decided yet.
