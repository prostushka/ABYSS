"""Original voxel sculptures. Merge coplanar faces on each articulated part.
Local axes: right, forward, up. The GPU image uses only the visible surface.
"""

import math
import struct
from collections import defaultdict

vox = {}
parts = []
batches = []


def box(x, y, z, X, Y, Z, c):
    for i in range(x, X):
        for j in range(y, Y):
            for k in range(z, Z):
                if c:
                    vox[i, j, k] = c
                else:
                    vox.pop((i, j, k), None)


def ball(x, y, z, rx, ry, rz, c):
    for i in range(math.floor(x - rx), math.ceil(x + rx)):
        for j in range(math.floor(y - ry), math.ceil(y + ry)):
            for k in range(math.floor(z - rz), math.ceil(z + rz)):
                if ((i + 0.5 - x) / rx) ** 2 + ((j + 0.5 - y) / ry) ** 2 + (
                    (k + 0.5 - z) / rz
                ) ** 2 <= 1:
                    vox[i, j, k] = c


def stem(a, b, c):
    count = 1 + int(2 * math.dist(a[:3], b[:3]))
    for i in range(count + 1):
        x, y, z, r = [u + (v - u) * i / count for u, v in zip(a, b)]
        ball(x, y, z, r, r, r, c)


def tone(bone, corner, axis, sign, w, h, color, step):
    """Bake soft self-shadowing into five spare bits in the face normal.
    These two bits of rim light and three bits of occlusion travel with
    the bone. The light facing the viewer is still evaluated at runtime.
    """
    if color in (IRIS, SCLERA, GLINT, 5):
        return 0
    p = list(corner)
    p[(axis + 1) % 3] += w * 0.5
    p[(axis + 2) % 3] += h * 0.5
    p[axis] += sign * 0.51
    x, y, z = (v * step for v in p)
    shade = 0
    rim = 0
    if bone == 1:
        # Pale crown fading into shadow. Bring out one cheek and the
        # underside of the downturned mouth in the reflected lamp.
        shade = 1.1 + 0.26 * max(0, z - 19) + 0.17 * max(0, -x)
        shade += 0.24 * max(0, 14 - y)
        if z > 10 and z < 19 and abs(x) < 9:
            shade += 1.3
        if z > 24:
            shade += 0.7
        rim = max(0, (abs(x) - 11) / 2.7, (z - 31) / 3, (6 - y) / 5)
    elif bone == 0:
        shade = 1.6 + 0.30 * max(0, -x) + 0.18 * max(0, 2 - y)
        if z > 46 and abs(x) < 5:
            shade += 1.6
        if z < 39:
            shade += 1
        rim = max(0, (abs(x) - 7) * 0.8, (z - 48) * 0.5)
    else:
        shade = 1.6 + (0.95 if x < 0 else 0.12 * max(0, x - 11)) + 0.32 * max(0, 2 - y)
        rim = max(0, (abs(x) - 13) * 1.3, -y - 0.7)
    # A short fan of rays under ledges and skin folds.
    hit = 0
    for u, v in ((-1, -1), (-1, 1), (1, -1), (1, 1)):
        q = p.copy()
        q[(axis + 1) % 3] += u * 0.88
        q[(axis + 2) % 3] += v * 0.88
        for distance in (0, 1, 2):
            q[axis] = p[axis] + sign * distance
            if tuple(map(math.floor, q)) in vox:
                hit += 1
                break
    shade += 0.48 * hit
    if bone == 1 and axis == 2 and sign > 0 and y > 13:
        shade += 1
    return (min(3, round(rim)) << 3) | min(7, round(shade))


def finish(bone, walker=True, step=1):
    faces = []
    for axis in range(3):
        u, v = (axis + 1) % 3, (axis + 2) % 3
        for sign in (-1, 1):
            planes = defaultdict(dict)
            for p, col in vox.items():
                q = list(p)
                q[axis] += sign
                if tuple(q) not in vox:
                    planes[p[axis] + int(sign > 0)][p[u], p[v]] = col
            for plane, cells in planes.items():
                for x, y in sorted(cells):
                    if (x, y) not in cells:
                        continue
                    c = cells[x, y]
                    w = h = 1
                    while cells.get((x + w, y)) == c:
                        w += 1
                    while all(cells.get((x + i, y + h)) == c for i in range(w)):
                        h += 1
                    for i in range(w):
                        for j in range(h):
                            del cells[x + i, y + j]
                    pos = [0] * 3
                    pos[axis] = plane
                    pos[u] = x
                    pos[v] = y
                    normal = axis * 2 + int(sign > 0)
                    if walker:
                        normal |= tone(bone, pos, axis, sign, w, h, c, step) << 3
                        pos = [a * step for a in pos]
                        w, h = w * step, h * step
                    faces.append(struct.pack("bbbBBBBB", *pos, w, h, normal, c, bone))
    if walker:
        lo = [min(a) * step for a in zip(*vox)]
        hi = [(max(a) + 1) * step for a in zip(*vox)]
        batches.append(struct.pack("<H6b", len(faces), *lo, *hi))
    vox.clear()
    parts.extend(faces)


# Hunter. Back, belly, dorsal blade, pectoral fins and gill slits.
ball(0, 4, 0, 6.6, 16.3, 6.1, 1)
ball(0, 13, 0.4, 5.6, 7.6, 4.7, 1)
for x, y, z in vox:
    if z < -2:
        vox[x, y, z] = 3 if z < -4 else 2
    if z >= 4:
        vox[x, y, z] = 4
for z in range(4, 11):
    box(-1, -6, z, 1, 6 - (z - 4) * 5 // 3, z + 1, 4 if z < 7 else 1)
for s in (-1, 1):
    for i in range(9):
        x = s * (5 + i) - (s == 1)
        box(x, 1 - i, -2 - i // 3, x + 1, 9 - 2 * i, -1 - i // 3, 2 if i < 4 else 1)
    for i in (0, 2, 4):
        box(5 if s > 0 else -7, 5 + i, -2, 7 if s > 0 else -5, 6 + i, 2, 5)
# Massive blunt head, orange lamps in dark sockets.
box(-6, 13, -5, 6, 23, -1, 0)
box(-5, 17, -2, 5, 20, 0, 5)
for s in (-1, 1):
    a = 3 if s > 0 else -6
    box(a, 15, 0, a + 3, 18, 3, 5)
    box(a + int(s < 0), 16, 1, a + 2 + int(s < 0), 18, 2, 6)
    box(a + int(s < 0), 17, 1, a + 2 + int(s < 0), 19, 2, 7)
    box(a, 14, 2, a + 3, 18, 3, 4)
for x in (-4, -2, 1, 3):
    y = 19 - int(abs(x + 0.5) > 3)
    box(x, y, -2 if abs(x + 0.5) > 3 else -1, x + 1, y + 1, 1, 8)
finish(0, False)
ball(0, 14, -3, 4.9, 6.3, 1.8, 3)
box(-4, 14, -3, 4, 19, -2, 5)
for x in (-3, 2):
    box(x, 18, -3, x + 1, 19, -1, 8)
finish(1, False)
stem((0, -7, 0, 4.3), (0, -18, 0, 1.6), 1)
for z in range(9):
    for side in (-1, 1):
        h = z if side > 0 else -z - 1
        box(-1, -20 - z * 3 // 4, h, 1, -14 - z, h + 1, 4 if z < 3 else 1)
finish(2, False)
for i in range(5):
    x = 2 * i - 4
    for j in range(9 - (i % 2)):
        y = 8 - j // 3 - int(math.sin(j * 0.8 + i) * 1.3)
        box(x, y, -5 - j, x + 1, y + 2, -4 - j, 2)
    finish(3 + i, False)
hunter = len(parts)
# Wanderer. The body uses the original 54 cm grid. Palette indices are
# shared with model.c, with a second, smaller grid only for the face.
SKIN, BONE, SHADE, ASH, KELP, STEM = range(10, 16)
GLINT, SCLERA, IRIS, LID, LIP, RUSSET, WAX, DEEP = range(16, 24)

# Rounded hunch behind the neck, narrow waist and an exposed rib cage.
ball(0, 0, 29, 5.8, 4, 5, ASH)
stem((0, 0, 30, 3.8), (0, -1, 42, 5), ASH)
ball(0, -1, 43, 9, 5.4, 8.5, SKIN)
ball(0, -2, 48, 7.3, 4.6, 5.4, ASH)
stem((-9, 0, 46, 3.7), (9, 0, 46, 3.7), SKIN)
stem((0, -1, 48, 4.3), (0, 4, 54, 3.7), SKIN)
for s in (-1, 1):
    for j in range(5):
        h = 37 + j * 2
        stem(
            (s, 4, h, 0.9),
            (s * (5 + j * 0.75), 2.6, h + 1.6, 1),
            BONE if j > 1 else SKIN,
        )
    # Trapezius, clavicles, sinews and two deep grooves under the jaw.
    stem((s * 2, -1, 50, 3), (s * 9, 0, 46.6, 2.9), SKIN)
    stem((s * 1.1, 5, 46, 0.86), (s * 8, 3.1, 48, 1), BONE)
    stem((s * 1, 4, 46, 1), (s * 3.1, 4, 54, 1.3), ASH)
    stem((s * 1, 5, 46, 0.78), (s * 3.5, 5, 53, 0.81), BONE)
    stem((s * 7, -4, 45, 1.4), (s * 2, -5.7, 41, 0.9), ASH)
for i in range(16):
    x = math.sin(i * math.pi / 8) * 5.5
    y = math.cos(i * math.pi / 8) * 4
    stem((x, y, 31, 1.7), (x * 1.35, y * 1.32, 25 - i % 4, 1.4), KELP + i % 2)
# Ribbons of kelp caught on the left shoulder and down the back.
for s, n in ((-1, 4), (1, 2)):
    for i in range(n):
        x = s * (7 + i)
        stem((x, -4, 47, 1), (x, 0, 50, 1.2), KELP)
        stem((x, 0, 50, 1.2), (x, 4, 47, 1), KELP + i % 2)
        stem((x, 4, 47, 1), (x + s, 4, 45 - (i * 5) % 9, 0.76), KELP + i % 2)
        stem((x, -4, 48, 1), (x - s * 2, -6, 42 - (i * 3) % 8, 0.8), KELP)
finish(0)


def profile(z, rows):
    """Interpolate a stack of transverse sections of the head."""
    for i in range(len(rows) - 1):
        a, b = rows[i], rows[i + 1]
        if a[0] <= z <= b[0]:
            f = (z - a[0]) / (b[0] - a[0])
            return [x + (y - x) * f for x, y in zip(a[1:], b[1:])]
    raise ValueError(z)


# Head in thirds of a body voxel relative to the neck pivot (0,4,53).
# Height, half-width, back, side seam and front. Broader temples,
# elongated jaw and narrow chin. Coarser steps at the back of the skull.
skull = [
    (-10, 3, 7, 10, 14),
    (-8, 6, 2, 10, 16),
    (-5, 9, -2, 8, 17),
    (0, 11, -6, 7, 17),
    (5, 12, -9, 6, 16),
    (10, 14, -12, 5, 16),
    (14, 14, -14, 4, 15),
    (18, 14, -15, 3, 15),
    (22, 15, -16, 3, 17),
    (27, 15, -16, 2, 16),
    (32, 13, -13, 1, 13),
    (36, 9, -9, 1, 10),
    (38, 5, -4, 1, 6),
    (39, 2, -1, 1, 3),
]
for z in range(-10, 39):
    width, back, mid, front = profile(z + 0.5, skull)
    for x in range(-15, 16):
        a = abs(x)
        if a >= width:
            continue
        r = math.sqrt(1 - (a / width) ** 2)
        y0 = round((mid + (back - mid) * r) / 2) * 2
        y1 = round(mid + (front - mid) * r**0.78)
        m = SKIN
        if z >= 21:
            m = ASH if z > 27 or a > 10 else SKIN
            y1 = round(y1 / 2) * 2
            if z == 24 + a // 6 and a < 8:
                y1 -= 1
        if 12 <= z <= 19:
            # One continuous, recessed eye socket with dark inner corners.
            y1 -= max(0, 3 - abs(z - 16) // 2 - max(0, a - 6))
            m = DEEP if a <= 8 else ASH
        if 6 <= z <= 12 and 4 <= a <= 12:
            y1 += max(0, 3 - (abs(z - 10) + abs(a - 8)) // 2)
            m = BONE if z >= 9 else SKIN
        if -4 <= z < 7 and a > 5:
            y1 -= max(0, 2 - (abs(z - 4) + abs(a - 9)) // 2)
            m = ASH if z < 5 else SKIN
        if a > width * 0.88:
            m = ASH
        box(x, y0, z, x + 1, y1, z + 1, m)

# Pinched ears, heavy brow and the long planes either side of the nose.
for s in (-1, 1):
    stem((14 * s, 3, 8, 2), (16 * s, 1, 15, 2.2), SKIN)
    ball(15.6 * s, 3.1, 13, 1.5, 1.6, 3.8, RUSSET)
    stem((15 * s, 4, 11, 0.94), (16 * s, 4, 14, 0.91), SHADE)
    stem((0, 17, 20, 2.6), (7 * s, 16.3, 21.5, 2.8), SKIN)
    stem((7 * s, 16, 21.5, 2.52), (13 * s, 10, 19, 1.8), SKIN)
    stem((s, 19, 20, 1), (8 * s, 17.4, 21.4, 1), BONE)
    stem((s * 3, 15, 13, 1.4), (s * 10, 12, 10, 1.5), ASH)
    stem((s * 3, 16, 11, 1.1), (s * 9, 15, 9, 1.2), BONE)
    stem((s * 3, 17, 6, 1.4), (s * 8, 14, -3, 1), SKIN)
    stem((s * 5, 16, 5, 0.9), (s * 8, 14, 1, 0.9), RUSSET)

# Recess the lid, taper the ends of the sclera and set a small, wet eye.
for x in range(-9, 10):
    a = abs(x)
    y = 16 - a * a // 16
    box(x, 8, 13, x + 1, y, 19, DEEP)
    if a < 6:
        bottom = 14 + (a >= 4) + (a == 6)
        top = 17 + (a <= 1) - (a >= 5)
        box(x, y - 1, bottom - 1, x + 1, y + 1, bottom, LID)
        box(x, y - 1, bottom, x + 1, y + 1, top, SCLERA if a < 5 else LID)
        if a < 2:
            box(x, y, bottom, x + 1, y + 1, top, IRIS)
        box(x, y, top, x + 1, y + 1, 19, SHADE)
box(0, 16, 15, 1, 17, 18, 5)
box(1, 16, 16, 2, 17, 17, GLINT)

# Narrow bridge, hooked bulb and undercut nostrils.
stem((0.5, 15, 13, 1.9), (0.2, 20, 6, 2.15), SKIN)
stem((0.4, 16, 12, 1), (0.1, 22.4, 5.2, 1.25), WAX)
ball(0.25, 21, 5, 2.3, 3, 2.25, WAX)
for s in (-1, 1):
    ball(0.5 + s * 2.7, 18.5, 5, 2, 2.2, 1.65, BONE)
    ball(0.5 + s * 2.7, 20.2, 4.25, 1.2, 1.3, 0.8, SHADE)
    stem((0.5 + s * 1.45, 17.5, 4, 0.85), (0.5 + s * 1.1, 18, 1, 0.94), SKIN)

# Downturned mouth. Uneven lips, a deep seam and a heavy chin.
ball(0.5, 14, -6, 6, 4, 4, SKIN)
for x in range(-8, 9):
    a = abs(x)
    z = -round((a / 4.3) ** 2) - (x < -5)
    y = 19 - round(a * a / 14)
    box(x, 9, z - 2, x + 1, y, z + 1, LIP)
    box(x, 10, z, x + 1, y + 1, z + 1, SHADE)
    if a < 8:
        box(x, 11, z + 1, x + 1, y + 1, z + 2, LIP)
        box(x, 11, z - 2, x + 1, y + 1, z, LIP)
        if a < 5:
            box(x, y, z - 2, x + 1, y + 1, z - 1, BONE)
    if a <= 5:
        box(x, 14, z - 4, x + 1, y - 1, z - 2, ASH)
# Join the facial relief to the skull. Keep the recessed eye visible.
for x in range(-14, 15):
    for z in range(-9, 25):
        front = max((y for y in range(27) if (x, y, z) in vox), default=0)
        for y in range(1, front):
            vox.setdefault((x, y, z), ASH)
# The face is 18 cm per voxel. At 45 m each detail is already below
# one projected pixel. Decimate to the body grid while retaining the
# eyelid, pupil, lip seam and overall silhouette.
portrait = vox.copy()
finish(1)
samples = defaultdict(list)
for (x, y, z), c in portrait.items():
    samples[x // 3, y // 3, z // 3].append(c)
for cell, colors in samples.items():
    if len(colors) < 13:
        continue
    for priority in (GLINT, 5, IRIS, SCLERA, LIP):
        if priority in colors:
            vox[cell] = priority
            break
    else:
        vox[cell] = max(colors, key=colors.count)
finish(1, step=3)
for side, s in enumerate((-1, 1)):
    # Hand and forearm as a swinging, tapered limb with bent elbow.
    stem((9 * s, 0, 46, 3.7), (12 * s, -1, 30, 2.15), 10)
    stem((12 * s, -1, 30, 2.55), (12 * s, 3, 17, 1.6), 10)
    ball(12 * s, 3, 15, 3.4, 2.1, 4.4, 10)
    for i in range(4):
        a = (10 + i * 1.55) * s
        stem((a, 3, 14, 1.2), (a + s * 0.65, 5, 10 + (i - 1) ** 2 * 0.53, 0.95), SKIN)
        stem(
            (a + s * 0.65, 5, 10 + (i - 1) ** 2 * 0.53, 0.95),
            (a, 7, 7 + (i - 1) ** 2 * 0.52, 0.84),
            BONE,
        )
    stem((10 * s, 4, 16, 1.35), (8 * s, 7, 12, 0.91), SKIN)
    for i in range(3):
        stem(
            ((9 + i) * s, 1, 35 + i * 2, 1),
            ((10 + i) * s, 2, 30 + i * 2, 0.86),
            14 + i % 2,
        )
    finish(2 + side)
    stem((s * 3, 0, 28, 3.7), (s * 4, 2, 15, 2.4), 10)
    stem((s * 4, 2, 15, 2.5), (s * 5, 0, 3, 1.9), 10)
    ball(5 * s, 1.5, 2, 3.4, 5.3, 2.3, 13)
    box(2 if s > 0 else -8, -1, 0, 8 if s > 0 else -2, 7, 2, 13)
    for i in range(3):
        x = (3 + i * 2) * s
        box(x - 1, 5, 0, x + 1, 9 - i, 2, 11)
    finish(4 + side)
counts = [struct.unpack_from("<H", record)[0] for record in batches]
assert len(batches) == 7 and sum(counts) + hunter == len(parts)
print("Merged quads: hunter", hunter, "walker", counts)
with open("creatures.bin", "wb") as f:
    f.write(struct.pack("<I", hunter))
    f.writelines(batches)
    f.writelines(parts)
