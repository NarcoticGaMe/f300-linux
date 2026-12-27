# Safety

This projector has a hot lamp, a fan nobody can measure, and a mains power supply
that is probably inside the case. That last part is a deduction from the mains socket and
the label: we never opened it.

## What the software can and cannot see

- It measures the temperature of the **chip**, not of the lamp.
- It drives the fan but **cannot tell whether the fan is really turning**. Your
  ears are the only fan sensor.
- In a controlled 30-minute test the chip levelled off at 48 to 50 °C after about 20
  minutes. The longest real use so far is a film with **61 minutes** of lamp, 53 °C at
  most. The configured limit is 3 hours, so anything beyond an hour is untested.
- The lamp has never been tested for long **together with keystone correction**. We
  estimate 55 to 58 °C, but have not measured it.

## Protections in place

- The lamp never turns on by itself: it needs a button press.
- It turns off after 3 hours, or when the chip reaches 65 °C. The 3-hour limit has
  only been tested in simulation.
- It turns off when there has been no valid HDMI picture for 30 seconds, when the
  fan is not being driven, or when nothing has confirmed a live picture for 45
  seconds.
- A watchdog restarts the projector if Linux hangs. In testing it fired 10 times
  out of 10, in a little over 2 seconds.
- A second, independent check covers the case where the main program hangs. It
  passed 2 deliberate hangs out of 2, reacting after 3 seconds. It also has its own
  limits of 75 °C and 3 hours plus 30 seconds, tested only in simulation.

## The fan now stops by itself

In the version installed on 26 December the fan stops when the projector is idle. With
the lamp on it is always driven, and it keeps running for at least 5 minutes after the
lamp turns off. Do not unplug the projector before that. See [daily use](daily-use.md#fan).

## Rules we followed

1. Stay in the room while the lamp is on. Do not fall asleep with it on.
2. Lamp on and fan stopped, or a burning smell: **pull the plug**.
3. Hard surface, air vents free. Not on a blanket.
4. Never look into the lens.
5. Make a complete, verified backup before the first write.
6. Try everything in RAM first: remove power and nothing has changed.

## The USB cable

The projector and the computer must not feed each other through USB. We used a
USB cable with the **5 V wire cut** and insulated, with ground and data intact,
and checked it with a multimeter before connecting it. Do the same check: wire
colours are not guaranteed.
