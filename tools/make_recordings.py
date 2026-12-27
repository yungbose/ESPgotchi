#!/usr/bin/env python3
"""Generate five-second IMU replays in screen axes, in g and degrees per second."""
from math import cos, pi, radians, sin
from pathlib import Path
from random import Random
import sys

OUT = Path(__file__).resolve().parents[1] / "firmware/tests/recordings"
DT = .01


def pose(name, t):
    """Horizontal displacement in metres, right edge down and top forward in degrees."""
    if name == "tilt_circle":
        phase = 2 * pi * t / 5
        radius = 28 * sin(phase / 2) ** 2
        return 0, radius * cos(phase), radius * sin(phase)
    if name == "still" or not .5 < t < 1.2:
        return 0, 0, 0
    # Ease the hand into and out of a 5 Hz swing, with a little wrist rotation.
    u = min(1, (t - .5) / .15, (1.2 - t) / .15)
    envelope = u ** 3 * (10 - 15 * u + 6 * u ** 2)
    phase = 2 * pi * 5 * (t - .5)
    travel = .046 if name == "hard_shake" else .026
    return travel * envelope * cos(phase), 4 * envelope * sin(phase), 0


def write(name):
    noise = Random(42)
    with (OUT / f"{name}.csv").open("w") as f:
        f.write("t,ax,ay,az,gx,gy,gz\n")
        for i in range(500):
            t = i * DT
            x, roll, pitch = pose(name, t)
            x0, r0, p0 = pose(name, t - DT)
            x1, r1, p1 = pose(name, t + DT)
            side = (x1 - 2 * x + x0) / (DT * DT * 9.81)
            dr, dp = (r1 - r0) / (2 * DT), (p1 - p0) / (2 * DT)
            # Express world acceleration and angular velocity in the moving screen axes.
            r, p = radians(roll), radians(pitch)
            y = cos(r) + side * sin(r)
            accel = (side * cos(r) - sin(r), y * cos(p), -y * sin(p))
            gyro = (dp, -dr * sin(p), -dr * cos(p))
            values = [a + noise.gauss(0, .002) for a in accel]
            values.extend(g + noise.gauss(0, .05) for g in gyro)
            f.write(f"{t:.2f}," + ",".join(f"{v:.6f}" for v in values) + "\n")


if __name__ == "__main__":
    if sys.argv[1:] == ["--preview-shake"]:
        # The demo supplies the complete hand input, including the one-shot swings.
        # Pipe to tools/preview.sh PACK OUT to inspect every tenth of a second.
        print("0 long")
        for i in range(74, 134):
            print(f"{i/10:.1f} shot shake-{i:03}")
        print("13.5 end")
        sys.exit()
    OUT.mkdir(exist_ok=True)
    for recording in ("shake", "hard_shake", "tilt_circle", "still"):
        write(recording)
