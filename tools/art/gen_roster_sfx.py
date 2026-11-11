"""Regenerate the nine original placeholder sounds for the three new heroes."""

import math
import random
import struct
import wave
from pathlib import Path


SAMPLE_RATE = 24_000
OUTPUT = Path(__file__).resolve().parents[2] / "assets" / "audio" / "sfx"
SOUNDS = {
    "breche_garde": (0.38, (160, 242, 367), 0.13, -82),
    "breche_lance": (0.43, (91, 151, 290), 0.20, -220),
    "breche_coup": (0.24, (99, 201, 494), 0.21, -320),
    "severe_braise": (0.50, (119, 187, 316), 0.47, 180),
    "severe_couronne": (0.58, (82, 169, 292), 0.52, -80),
    "severe_coup": (0.29, (167, 293, 513), 0.37, 205),
    "demain_dash": (0.19, (320, 574, 942), 0.16, 880),
    "demain_echo": (0.34, (256, 493, 817), 0.10, -435),
    "demain_coup": (0.20, (141, 375, 780), 0.32, -280),
}


def synthesize(length, tones, noise, drift, rng):
    samples = []
    previous_noise = 0.0
    for index in range(int(SAMPLE_RATE * length)):
        time = index / SAMPLE_RATE
        hiss = rng.uniform(-1, 1)
        high_pass = hiss - previous_noise
        previous_noise = hiss
        envelope = min(1, time / 0.009) * math.exp(-5.3 * time / length) * (1 - time / length)
        signal = sum(
            math.sin(math.tau * (frequency * time + 0.5 * drift * time * time)) * (0.48 / (partial + 1))
            for partial, frequency in enumerate(tones)
        )
        signal += high_pass * noise * (0.62 + 0.23 * math.sin(math.tau * 34 * time))
        samples.append(round(max(-1, min(1, signal * envelope)) * 30000))
    return struct.pack("<" + "h" * len(samples), *samples)


def main():
    rng = random.Random(31049)
    for name, (length, tones, noise, drift) in SOUNDS.items():
        with wave.open(str(OUTPUT / (name + ".wav")), "wb") as file:
            file.setparams((1, 2, SAMPLE_RATE, 0, "NONE", "not compressed"))
            file.writeframes(synthesize(length, tones, noise, drift, rng))


if __name__ == "__main__":
    main()
