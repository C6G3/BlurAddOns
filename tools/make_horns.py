"""Makes most of the sounds in sounds/, worked out from numbers: horns and sirens, which go on without a gap when they are played again and again, and
the relay of the indicators. lever.wav is a recording, and doesn't come from here.

    python tools/make_horns.py

Needs numpy. Only needed after a change in here.
"""

import wave
from pathlib import Path

import numpy as np

FOLDER = Path(__file__).resolve().parent.parent / "sounds"
RATE = 22050


def loop(seconds):
    """The times of all samples."""
    return np.arange(round(RATE * seconds)) / RATE


def tone(turns, brightness, highest, pitch):
    """A tone with overtones. turns: how often it has gone round until each sample. Overtones above what the file can hold are left out."""
    result = np.zeros_like(turns)
    for number in range(1, highest + 1):
        audible = np.clip((RATE * 0.45 - pitch * number) / (RATE * 0.05), 0, 1)
        result += np.sin(2 * np.pi * number * turns) * audible * number ** -brightness
    return result


def through(signal, *bells):
    """The housing: it brings out some pitches. The signal goes round, so its end fits its beginning."""
    spectrum = np.fft.rfft(signal)
    pitch = np.fft.rfftfreq(len(signal), 1 / RATE)
    shape = np.full_like(pitch, 0.18)
    for middle, width, strength in bells:
        shape += strength * np.exp(-(((pitch - middle) / width) ** 2))
    return np.fft.irfft(spectrum * shape, len(signal))


def keep(name, signal, loudness=0.8, rate=RATE, pressed=True):
    """pressed: what is quiet gets louder, and all of it a bit sharper."""
    FOLDER.mkdir(exist_ok=True)
    if pressed:
        signal = np.tanh(1.6 * signal / np.abs(signal).max())
    samples = (signal / np.abs(signal).max() * loudness * 32767).astype("<i2")
    with wave.open(str(FOLDER / name), "wb") as file:
        file.setnchannels(1)
        file.setsampwidth(2)
        file.setframerate(rate)
        file.writeframes(samples.tobytes())
    print(f"{name}: {len(samples) / rate:.2f} s, {len(samples) * 2 // 1024} KB")


# The horn of a car as one hears it from its seats: the two notes, and how strong each overtone is, with where it is in its turn at the beginning.
HORN = {
    426: [(1, 2.1), (0.442, -1.57), (0.677, 0.32), (0.332, 1.4), (0.169, 2.95), (0.18, -1.51), (0.055, -0.27), (0.025, 1.55), (0.008, 2.65)],
    512: [(0.36, 1.29), (0.347, 1.73), (0.185, -2.34), (0.096, 1.79), (0.067, 1.32), (0.015, -1.95), (0.005, -3.0)],
}


def horn(seconds=2.0):
    """No horn is quite steady: each overtone gets a little louder and quieter, a few times per second."""
    t = loop(seconds)
    chance = np.random.default_rng(8)
    signal = np.zeros_like(t)
    for pitch, overtones in HORN.items():
        for number, (strength, phase) in enumerate(overtones, 1):
            life = sum(np.sin(2 * np.pi * (turns / seconds) * t + chance.uniform(0, 2 * np.pi)) * chance.uniform(0, 1) for turns in (3, 5, 7, 11))
            signal += strength * (1 + 0.025 * life) * np.cos(2 * np.pi * pitch * number * t + phase)
    keep("horn.wav", signal, 0.95, pressed=False)


def police_horn():
    """A deep one with four pitches that rub against each other: it is heard through closed windows."""
    t = loop(1.0)
    signal = sum(tone(pitch * t, 0.55, 40, pitch) * share for pitch, share in ((155, 1.0), (157, 0.8), (196, 0.9), (233, 0.7)))
    signal *= 1 + 0.25 * np.sin(2 * np.pi * 31 * t)
    keep("police horn.wav", through(signal, (520, 260, 1.0), (1300, 500, 0.9), (2600, 600, 0.35)), 0.9)


def sweep(name, seconds, low, high, rising, loudness=0.85):
    """A siren that goes up and down between two pitches. rising: which part of the time it goes up."""
    t = loop(seconds)
    at = (t / seconds) % 1
    height = np.where(at < rising, at / rising, 1 - (at - rising) / (1 - rising))
    height = 0.5 - 0.5 * np.cos(np.pi * height)
    pitch = low * (high / low) ** height
    turns = np.cumsum(pitch) / RATE
    pitch *= round(turns[-1]) / turns[-1]  # it ends where it began
    turns = np.concatenate(([0], np.cumsum(pitch)[:-1])) / RATE
    keep(name, through(tone(turns, 0.9, 12, pitch), (1100, 600, 1.0), (2600, 900, 0.45)), loudness)


def two_tones():
    """The European one: two notes, a fourth apart."""
    seconds, parts = 1.2, (435, 580)
    t = loop(seconds)
    second = np.clip((np.abs((t / seconds) % 1 - 0.75) < 0.25).astype(float), 0, 1)
    pitch = parts[0] + (parts[1] - parts[0]) * second
    turns = np.cumsum(pitch) / RATE
    pitch *= round(turns[-1]) / turns[-1]
    turns = np.concatenate(([0], np.cumsum(pitch)[:-1])) / RATE
    keep("two tones.wav", through(tone(turns, 0.7, 20, pitch), (900, 400, 0.8), (1900, 700, 1.0)))


CLICK_RATE = 44100


def knock(length, at, *bells, noise=0.5, seed=1):
    """Something small hits something: a very short rush, and then the parts ring. bells: pitch, how loud, and seconds until it has faded to a third."""
    t = np.arange(round(CLICK_RATE * length)) / CLICK_RATE - at
    rings = sum(loud * np.sin(2 * np.pi * pitch * t + number) * np.exp(-t.clip(0) / fades) for number, (pitch, loud, fades) in enumerate(bells))
    rush = np.random.default_rng(seed).normal(size=len(t)) * noise * np.exp(-t.clip(0) / 0.0011)
    begins = np.clip(t / 0.00015, 0, 1)  # not from one sample to the next: that would crackle
    return (rings + rush) * begins


def relay():
    """The indicators: the little relay behind the dashboard, how it snaps shut, and how it lets go again, a bit lower and quieter."""
    shut = knock(0.09, 0.002, (2350, 0.55, 0.0045), (3900, 0.4, 0.003), (1120, 0.5, 0.008), (310, 0.35, 0.013), seed=3)
    shut += knock(0.09, 0.0085, (2600, 0.2, 0.003), (1200, 0.2, 0.005), noise=0.2, seed=4)  # it bounces once
    keep("indicator on.wav", shut, 0.75, CLICK_RATE)
    opens = knock(0.09, 0.002, (1850, 0.5, 0.005), (3100, 0.3, 0.003), (880, 0.55, 0.009), (260, 0.35, 0.014), noise=0.4, seed=5)
    keep("indicator off.wav", opens, 0.6, CLICK_RATE)


if __name__ == "__main__":
    horn()
    police_horn()
    sweep("wail.wav", 4.6, 620, 1480, 0.42)
    sweep("yelp.wav", 0.95 / 2 * 2, 640, 1420, 0.35)
    two_tones()
    relay()
