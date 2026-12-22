"""Build the two campaign sectors and bake collision from exactly the same geometry."""

import struct
import zlib

import numpy as np
from navigation import navigation

y, x = np.mgrid[-512:512, -512:512]
rng = np.random.default_rng(1987)


def begin(depth):
    global bed, material
    # Eroded ridges around a flatter shipping lane.
    relief = (
        7 * np.sin((x + y * 0.6) / 31)
        + 4 * np.cos(y / 11) * np.cos(x / 23)
        + 2 * np.sin((x - y) / 4)
    )
    bed = (depth + relief + 0.00014 * (x * x + y * y)).astype(int)
    material = (((x // 5) * 31 + (y // 7) * 17 + (x - y) // 4) % 5).astype(int)
    for i in range(1200):
        a, b = rng.integers(8, 1015, size=2)
        r = int(rng.integers(1, 5))
        bed[a - r : a + r, b - r : b + r] -= int(rng.integers(1, 6))


def stamp(mask, h, m):
    bed[mask] = np.minimum(bed[mask], h[mask] if isinstance(h, np.ndarray) else h)
    material[mask] = m


def ship(cx, cy, angle, deck, length):
    u = ((x - cx) * np.cos(angle) + (y - cy) * np.sin(angle)) * 44 / length
    v = -(x - cx) * np.sin(angle) + (y - cy) * np.cos(angle)
    hull = (abs(u) < 44) & (
        abs(v) < np.minimum(10, np.minimum((44 - u) * 0.60 + 1, (45 + u) * 1.3))
    )
    h = deck + np.floor(v * 0.24 + np.sin(u * 0.11)).astype(int)
    stamp(hull, h, 6)
    stamp(hull & ((abs(v) >= 8) | (u > 36)), h - 2, 7)
    for a, b, w, d, t, c in [
        (-19, 0, 10, 7, 9, 8),
        (-22, 0, 6, 6, 16, 9),
        (-26, 0, 4, 3, 22, 10),
        (-15, 0, 1, 1, 35, 7),
        (15, 0, 1, 1, 31, 7),
        (27, 0, 4, 5, 4, 8),
        (-36, 0, 3, 3, 5, 7),
    ]:
        stamp((abs(u - a) <= w) & (abs(v - b) <= d), h - t, c)
    for a in range(-4, 18, 8):
        for b in (-4, 4):
            stamp(
                (abs(u - a) < 3) & (abs(v - b) < 3),
                h - 4 - (b > 0) * 3,
                7 if a == 4 else 6,
            )
    for a in (-15, 15):
        stamp((abs(u - a) < 5) & (abs(v) < 1.2), h - 12, 7)


def cylinder(cx, cy, r, h, m):
    stamp((x - cx) ** 2 + (y - cy) ** 2 <= r * r, h, m)


def dome(cx, cy, r, h):
    d = np.hypot(x - cx, y - cy)
    cylinder(cx, cy, r + 2, h + 6, 11)
    cylinder(cx, cy, r + 1, h + 1, 12)
    stamp(d <= r, h - np.sqrt(np.maximum(0, r * r - d * d)).astype(int), 13)
    for a in range(0, 360, 45):
        t = np.deg2rad(a)
        cylinder(cx + round(np.sin(t) * r), cy + round(np.cos(t) * r), 2, h - 2, 11)
    cylinder(cx, cy, 4, h - r - 3, 14)
    cylinder(cx, cy, 1, h - r - 10, 15)


def pack():
    assert bed.min() > 20 and bed.max() < 300
    tiles = (bed + 512 * material).astype("<u2")
    nav = navigation(tiles)
    data = zlib.compress(tiles.tobytes() + nav.tobytes(), 9)
    print("sector", len(data), "bytes", "depth", bed.min(), bed.max())
    return data


begin(168)
for args in [
    (0, 167, 0, 139, 44),
    (-89, 113, -0.10, 132, 34),
    (94, 101, 0.15, 133, 34),
    (-117, 218, 0.49, 131, 45),
    (117, 211, -0.4, 134, 48),
    (-12, 275, 0.37, 140, 51),
    (201, 117, 0.76, 141, 48),
    (-210, 85, -0.6, 136, 35),
    (60, -116, 0.4, 145, 35),
    (-166, -73, -0.84, 136, 41),
    (168, -22, 0.64, 135, 36),
]:
    ship(*args)
for a, b in [(0, 147), (-89, 93), (94, 81), (35, 149)]:
    assert bed[b + 512, a + 512] >= 156
cylinder(35, 149, 2, 155, 16)
wrecks = pack()

begin(205)
# A pressure dome, two locks, conduits, a bank of cooling stacks and an aerial.
for v in [150, 159, 168]:
    stamp((x >= -67) & (x <= 76) & (abs(y - v) <= 2), 186, 11)
    stamp((x >= -67) & (x <= 76) & (abs(y - v) <= 2) & (x % 11 == 0), 185, 14)
dome(0, 161, 22, 168)
dome(-64, 160, 15, 175)
dome(57, 158, 17, 172)
for a in [0, 57]:
    stamp((abs(x - a) < 10) & (y >= 133) & (y <= 145), 173, 11)
    stamp((abs(x - a) < 7) & (y >= 131) & (y <= 135), 176, 12)
    stamp((abs(x - a) < 4) & (y >= 130) & (y <= 134), 178, 14)
    for s in (-1, 1):
        cylinder(a + s * 9, 133, 1, 169, 15)
for a in [-36, -29, -22]:
    cylinder(a, 151, 3, 163, 11)
    cylinder(a, 151, 2, 153, 13)
    cylinder(a, 151, 1, 152, 15)
for a, b in [(57, 156), (-61, 164), (38, 192)]:
    cylinder(a, b, 3, 145, 11)
    cylinder(a, b, 1, 132, 15)
    for i in range(-9, 10):
        cylinder(a + i, b, 1, 144 - i * i // 10, 13)
for a, b in [(0, 123), (57, 123)]:
    cylinder(a, b, 2, 183, 16)
for a, b in [(-86, 53), (135, 102), (-140, 260), (-66, -103)]:
    cylinder(a, b, 7, 188, 11)
    cylinder(a, b, 3, 174, 12)
    cylinder(a, b, 1, 164, 15)
station = pack()
with open("sectors.bin", "wb") as f:
    f.write(struct.pack("<II", len(wrecks), len(station)))
    f.write(wrecks + station)
