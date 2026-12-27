# Adjusting the picture from a phone (in development)

> [!IMPORTANT]
> **Tested only in simulation.** None of this has run on the projector or on a real
> phone, and it is not in the installed version. The code is on the branch
> [`claude/trapezio-foto`](https://github.com/NarcoticGaMe/f300-linux/tree/claude/trapezio-foto/linux/telefono),
> in `linux/telefono/`, with instructions in Italian. It will be merged after the
> source of the 26 December version arrives.

A page served by the projector over plain HTTP, with no external libraries. Photos and
videos stay on the phone: only numbers reach the projector.

| Function | How it is meant to work |
|---|---|
| Keystone | The projector shows 84 dots. The phone finds them in photos taken from different positions and works out how the wall is tilted. Usually 3 photos, no ruler or paper |
| Wall colour | One photo with a white sheet of paper on the wall. Red, green and blue are each reduced by at most 25%, so the picture gets a little darker |
| Sound | Three presets, or a measurement: 12 seconds of silence and 10 of noise, recorded as a video. Filters cut up to 9 dB and add at most 3 |
| Focus | A test screen, while you turn the ring by hand |
| Saved positions | Settings for different places |

There is no command to turn the lamp on, and none should be added. As with the
[remote](daily-use.md#phone-remote), there is no password.

## Limits known so far

- Keystone correction is for 16:9 pictures. Other shapes use the largest area that
  fits inside.
- It applies to the HDMI picture. Films from the PC use another program and need
  separate work.
- Keystone alone takes about 12 ms per picture, and at 60 pictures per second only
  16.7 ms are available. Adding colour may be too slow or too hot: it has to be
  measured on the projector.

## Before it can be installed

1. Check that iPhone and Galaxy can send photos and videos from a page without HTTPS.
2. Photograph the dots on a PC monitor.
3. On the projector with the lamp off, read which colour controls the chip offers.
4. Try the new version in RAM, measuring time per picture and temperature.
5. Try keystone on the wall and check with a tape measure that both diagonals match.
6. Compare colour and sound before and after.
