"""Conservative 4 m navigation cells from ABYSS' 1 m terrain heightfield."""
import numpy as np

def bounds(a, r):
    # Filter only rows and columns needed by the 251 x 251 grid.
    idx = np.arange(12,1013,4)
    ext = np.pad(a,r,mode="edge")
    lo = np.minimum.reduce([ext[:,idx+i] for i in range(2*r+1)])
    hi = np.maximum.reduce([ext[:,idx+i] for i in range(2*r+1)])
    return (np.minimum.reduce([lo[idx+i,:] for i in range(2*r+1)]),
            np.maximum.reduce([hi[idx+i,:] for i in range(2*r+1)]))

tiles = np.fromfile("floor.bin","<u2").reshape(1024,1024)
height = tiles & 511
blocked = (tiles >> 9) >= 6
# Reserve the launch vessel as well as submerged wrecks. All headings
# fit in 10 m, plus a two-metre half cell and rounding margin.
blocked[522:531,491:519] = True
_, wrecks = bounds(blocked,13)
shoal, _ = bounds(height,13)
low, high = bounds(height,6)
# Low 9 bits are safe centre depth, including tail, fins and feelers.
nav = np.where(wrecks, 0, shoal-6)
# High flag permits walking only with headroom and sufficiently gentle terrain.
walk = (~wrecks) & (shoal>=40) & (high-low<=14)
nav[walk] |= 512
np.asarray(nav, dtype="<u2").tofile("nav.bin")
