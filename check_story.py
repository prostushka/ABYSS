"""Run three cold boots in one new PPSSPP memory stick, then try the other ending."""

import os
import shutil
import subprocess
import tempfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
GAME = Path("PSP/GAME/ABYSS05")
PLAYER = os.environ.get("PPSSPP_HEADLESS", "PPSSPPHeadless")
END = [72, 102, 128, 128]
SHOTS = [
    [0.8, 1.4, 2.2, 5, 11, 16, 20, 21, 28.5, 30, 31.7, 33, 36, 39, 43, 55, 60, 65, 70],
    [
        1.4,
        11,
        17,
        29,
        32,
        33,
        34,
        35,
        36.5,
        37,
        39,
        42,
        44,
        46,
        49.5,
        53,
        55,
        57,
        59,
        65,
        74,
        87,
        94,
        100,
    ],
    [
        1.4,
        13,
        30,
        34,
        36,
        37,
        38,
        39,
        42,
        45.4,
        46.5,
        47.5,
        48.4,
        50.8,
        52,
        56,
        59.4,
        62,
        65,
        70.5,
        73,
        113,
        120,
        126,
    ],
    [1.4, 13, 46.5, 62, 70.5, 73, 126],
]


def run(root, index, trace, shots=None, audio=False):
    out = root / str(index + 1)
    out.mkdir(exist_ok=True)
    name = root / GAME
    if shots is None:
        shots = [(t, out / f"f{t}.png") for t in SHOTS[index]]
    command = [
        PLAYER,
        "--graphics=software",
        "--memstick",
        str(root),
        f"--timeout-emulated={END[index]}",
        "--timeout-wall=240",
        "--press=" + trace,
        "--frame-stats",
        "--screenshot-at=" + ",".join(f"{t:.5f}:{p}" for t, p in shots),
    ]
    if audio:
        command.append("--dump-audio=" + str(out / "mix.wav"))
    command.append(str(name / "EBOOT.PBP"))
    log = out / "run.log"
    with log.open("wb") as stream:
        result = subprocess.run(
            command,
            check=False,
            cwd=root,
            stdout=stream,
            stderr=subprocess.STDOUT,
            env=dict(os.environ, SDL_AUDIODRIVER="dummy"),
        )
    if result.returncode and "TIMEOUT (emulated)" not in log.read_text(
        errors="replace"
    ):
        raise RuntimeError(f"Emulator stopped early. See {log}")
    save = name / "watch.sav"
    actual = save.read_text().strip() if save.exists() else "missing"
    expected = ["AB05 1 0", "AB05 2 0", "AB05 3 2", "AB05 3 1"][index]
    if actual != expected or not all(
        p.is_file() and p.stat().st_size > 0 for _, p in shots
    ):
        raise RuntimeError(
            f"Run {index + 1} expected {expected}, found {actual}. Check frames in {out}"
        )
    print(f"Run {index + 1} OK  {actual}  {len(shots)} screenshots", flush=True)


def inputs():
    traces = (ROOT / "source/story_controls.txt").read_text().splitlines()
    # Do not press down at the final decision in the alternate playthrough.
    traces.append(traces[2].replace("70:64:0.15,", ""))
    return traces


def setup():
    root = Path(tempfile.mkdtemp(prefix="abyss05-"))
    print(f"Memory stick and captures in {root}", flush=True)
    (root / GAME).mkdir(parents=True)
    shutil.copyfile(ROOT / GAME / "EBOOT.PBP", root / GAME / "EBOOT.PBP")
    return root


if __name__ == "__main__":
    stick = setup()
    for i, trace in enumerate(inputs()):
        run(stick, i, trace)
