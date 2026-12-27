# Films from the PC, phone remote and fan

> [!NOTE]
> This describes the version installed on 26 December 2026. It runs on the projector,
> but **its source is not in this repository yet**: it is on the owner's PC and will
> be added in January. The code in `linux/` is the version before it.

## Turning the lamp on

With a live picture, press the button once:

1. one tone;
2. 6 seconds of silence, to listen for the fan;
3. three tones, and the lamp 2 seconds later.

Pressing again turns the lamp off at once. If the picture is lost during the wait,
the lamp does not turn on. This happened in a real test, when the HDMI cable moved,
and it is the intended behaviour.

## Films from the PC, without an HDMI cable

The PC sends the film over Wi-Fi with a command called `guarda` ("watch"), and the
projector's chip decodes it. When the film ends, the HDMI picture comes back by itself.

| Measured on real films | Result |
|---|---|
| Two films | 1 and 2 frames skipped |
| The second one | 24 and a half minutes, about 35,300 frames, 50 °C at most |

Keystone correction now works on films as well. That was checked with short silent
clips, not a whole film.

## Phone remote

A small page served by the projector over plain HTTP on the home Wi-Fi: volume,
keystone, pause, back 30 seconds, forward 60 seconds. Skipping is disabled when the PC
converts the film on the fly.

> [!WARNING]
> The page has **no password**. Anyone on the same Wi-Fi can use it and see the title
> of the film. It cannot turn the lamp on, and it was designed to accept only local
> connections. Never expose it to the Internet or use it on a shared network.

A second page, started by hand on the PC, shows the temperature over time.

## Fan

A chip reading says nothing about the lamp, so the rules are cautious:

| Situation | Fan |
|---|---|
| Lamp on, or about to turn on | Always on |
| After the lamp turns off | On for at least 5 more minutes |
| HDMI signal or film playing, lamp off | On |
| No signal, lamp cold | Stops after about 3 and a half minutes |

Why it stays on with a picture: with the fan stopped, playing a video took the chip to
52 °C in 2 minutes. At rest it stayed below 50 °C.

## Being worked on

- Fan by temperature when the lamp is off: stop at 40 °C, start at 50 °C. The 5 minutes
  after the lamp stay.
- On the remote: chip temperature, a button to turn the lamp **off**, and a list saying
  why each tone was played.
- Films that wait for the lamp, and pause when it turns off.
- [Signed updates over Wi-Fi](https://github.com/NarcoticGaMe/f300-linux/blob/claude/aggiornamenti-wifi/docs/wifi-updates.md): written, tested only in simulation.
- [Adjusting the picture from a phone](phone-adjustments.md): same state.
