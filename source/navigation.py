"""Conservative 4 m navigation cells from ABYSS' 1 m terrain heightfield."""

import numpy as np


def bounds(a, r):
    idx = np.arange(12, 1013, 4)
    ext = np.pad(a, r, mode="edge")
    lo = np.minimum.reduce([ext[:, idx + i] for i in range(2 * r + 1)])
    hi = np.maximum.reduce([ext[:, idx + i] for i in range(2 * r + 1)])
    return (
        np.minimum.reduce([lo[idx + i, :] for i in range(2 * r + 1)]),
        np.maximum.reduce([hi[idx + i, :] for i in range(2 * r + 1)]),
    )


def navigation(tiles):
    height = tiles & 511
    blocked = (tiles >> 9) >= 6
    # Reserve the launch vessel and wrecks, including room for the tail.
    blocked[522:531, 491:519] = True
    _, wrecks = bounds(blocked, 13)
    shoal, _ = bounds(height, 13)
    low, high = bounds(height, 6)
    nav = np.where(wrecks, 0, shoal - 6)
    walk = (~wrecks) & (shoal >= 40) & (high - low <= 14)
    nav[walk] |= 512
    return np.asarray(nav, dtype="<u2")


if __name__ == "__main__":
    navigation(np.fromfile("floor.bin", "<u2").reshape(1024, 1024)).tofile("nav.bin")
