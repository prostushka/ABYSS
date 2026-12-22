"""Generate short, fictional shortwave messages. Requires espeakng-loader, numpy, scipy.
Only synthesised waveforms are shipped in the PSP app, not the speech engine.
"""

import ctypes as c
import re
import struct
from pathlib import Path

import espeakng_loader as loader
import numpy as np
from scipy import signal

lib = loader.load_library()
rate = lib.espeak_Initialize(2, 0, str(loader.get_data_path()).encode(), 0)
assert rate > 0
buf = []


@c.CFUNCTYPE(c.c_int, c.POINTER(c.c_short), c.c_int, c.c_void_p)
def samples(data, length, events):
    if data and length:
        buf.append(c.string_at(data, 2 * length))
    return 0


lib.espeak_SetSynthCallback(samples)


def synth(text, lang, pitch):
    assert lib.espeak_SetVoiceByName(lang.encode()) == 0
    lib.espeak_SetParameter(1, 151 if lang == "ru" else 154, 0)
    lib.espeak_SetParameter(3, pitch, 0)
    data = text.encode("utf8") + b"\0"
    buf.clear()
    assert lib.espeak_Synth(data, len(data), 0, 1, 0, 1, None, None) == 0
    pcm = np.frombuffer(b"".join(buf), "<i2").astype(float)
    assert len(pcm) > rate * 0.5
    return pcm


def transmit(pcm, haunted):
    freq = 11025
    a = signal.resample_poly(pcm, freq, rate)
    a = signal.sosfilt(
        signal.butter(4, [290, 2760], fs=freq, btype="bandpass", output="sos"), a
    )
    a = np.tanh(a / (a.std() * 2.2))
    t = np.arange(len(a)) / freq
    a *= 0.78 + 0.07 * np.sin(29 * t) + 0.06 * np.sin(7 * t)
    if haunted:
        for i, k in ((0.09, 0.22), (0.223, 0.17), (0.442, 0.12)):
            n = int(freq * i)
            a[n:] += a[:-n] * k
    a = np.pad(a, (1600, 1300))
    hiss = signal.lfilter([1, -0.8], [1, -0.25], rng.standard_normal(len(a)))
    a += hiss * 0.019
    a[:1050] += hiss[:1050] * np.linspace(0.2, 0.015, 1050)
    a[-1250:] += hiss[-1250:] * np.linspace(0.145, 0.01, 1250)
    a[300:1100] += 0.16 * np.sin(np.arange(800) * 0.53)
    a[:75] *= np.linspace(0, 1, 75)
    a[-200:] *= np.linspace(1, 0, 200)
    return np.int8(np.clip(a * 109, -127, 127)).tobytes()


rng = np.random.default_rng(17)
bank = []
for row in Path("transmissions.def").read_text().splitlines():
    items = re.findall('"([^"]*)"', row)
    assert len(items) == 6 and max(map(len, items)) <= 40
    haunted = items[0] != "МОСТИК"
    for i, lang in enumerate(("ru", "en")):
        line = " ".join(items[2 + i * 2 : 4 + i * 2])
        y = transmit(synth(line, lang, 34 if haunted else 46), haunted)
        bank.append(y)
        print(lang, round(len(y) / 11025, 2), line)
Path("radio.bin").write_bytes(
    struct.pack(f"<{len(bank)}I", *map(len, bank)) + b"".join(bank)
)
