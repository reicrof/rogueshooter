"""Bake the short Ragwing impact for the game mixer, using no samples."""
from math import exp, sin, tanh, tau
from pathlib import Path
from random import Random
from struct import pack
import wave

rate = 48000
rng = Random(941)
track = [0.] * int(rate * .44)


def hit(start, duration, gain, pitch, fall, grit):
    # Each transient starts with a crack and drops in pitch as it dies away.
    phase = low = 0.
    for i in range(int(duration * rate)):
        u = i / (duration * rate)
        phase += tau * (pitch + fall * exp(-10 * u)) / rate
        noise = rng.uniform(-1, 1)
        low += .22 * (noise - low)
        pressure = sin(phase) + .29 * sin(phase * 1.87)
        crack = .35 * (noise - low) * exp(-12 * u) + 2 * low
        envelope = min(1, i / 17) * exp(-5 * u) * (1 - u)
        track[int(start * rate) + i] += gain * envelope * (pressure + grit * crack)


# Close crack, low chest impact and a softer tearing sound immediately behind it.
hit(0, .085, .52, 173, 560, 2.6)
hit(.003, .42, .83, 52, 95, .24)
hit(.017, .16, .35, 108, 212, 1.8)
# A cluster of short wet pops thins out towards the tail.
for _ in range(62):
    t = .008 + .32 * rng.random() ** 2
    hit(t, rng.uniform(.012, .075), rng.uniform(.09, .34) * exp(-5*t),
        rng.uniform(220, 1240), rng.uniform(140, 930), rng.uniform(.5, 1.8))

path = Path(__file__).resolve().parents[1] / 'assets/audio/ragwing-burst.wav'
path.parent.mkdir(exist_ok=True)
with wave.open(str(path), 'wb') as wav:
    wav.setparams((1, 2, rate, 0, 'NONE', ''))
    wav.writeframes(b''.join(pack('<h', round(28500 * tanh(v))) for v in track))
