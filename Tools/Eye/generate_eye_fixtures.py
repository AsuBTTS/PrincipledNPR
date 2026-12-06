"""Generate original triangulated Eye fixtures as OBJ, ready for UE import.

Each fixture uses +X as front, +Y as right and +Z as up. OBJ coordinates are
written in centimeters for this project's explicit import setup.
"""
import math
from pathlib import Path
import sys


class Obj:
    def __init__(self):
        self.parts = []
        self.vertices = 0

    def patch(self, name, loops, invert=False):
        self.parts.append(f"o {name}")
        count = len(loops[0])
        start = self.vertices + 1
        for loop in loops:
            for (x, y, z), _ in loop:
                self.parts.append(f"v {x:.6f} {y:.6f} {z:.6f}")
        for loop in loops:
            for _, (u, v) in loop:
                self.parts.append(f"vt {u:.6f} {v:.6f}")
        for row in range(len(loops) - 1):
            for col in range(count):
                cnext = (col + 1) % count
                a, b = start + row * count + col, start + row * count + cnext
                c, d = a + count, b + count
                faces = ((a, b, d), (a, d, c)) if invert else ((a, d, b), (a, c, d))
                for face in faces:
                    self.parts.append("f " + " ".join(f"{i}/{i}" for i in face))
        self.vertices += count * len(loops)

    def write(self, path):
        path.write_text("\n".join(self.parts) + "\n", encoding="ascii")


def radial_patch(radius_min, radius_max, rows, x_function):
    loops = []
    for row in range(rows + 1):
        radius = radius_min + (radius_max - radius_min) * row / rows
        points = []
        for index in range(48):
            angle = math.tau * index / 48
            y = math.cos(angle) * radius
            z = math.sin(angle) * radius
            # UE's OBJ importer reverses Y for handedness and flips the V coordinate.
            # The imported U must increase along the Eye frame's +Right axis.
            points.append(((x_function(radius), y, z), (0.5 - 0.5 * y, 0.5 + 0.5 * z)))
        loops.append(points)
    return loops


def build(out):
    out.mkdir(parents=True, exist_ok=True)
    for label, x_function in (
        ("Plane", lambda r: 0),
        ("Curved", lambda r: 0.26 * (1 - r * r)),
    ):
        mesh = Obj()
        mesh.patch(f"Eye{label}", radial_patch(0.0001, 1.0, 12, x_function))
        mesh.write(out / f"SM_NPREye{label}.obj")

    # Save physical parts as separate assets. Keep the inner disc behind the aperture
    # and let the cornea shell render as a distinct transparent surface in the demo.
    iris = Obj()
    iris.patch("Iris", radial_patch(0.0001, 1.0, 12, lambda r: -0.26 - 0.12 * (1 - r * r)))
    iris.write(out / "SM_NPREyeInner.obj")
    aperture = Obj()
    aperture.patch("Aperture", radial_patch(0.8, 1.0, 4, lambda r: 0.02))
    aperture.write(out / "SM_NPREyeAperture.obj")
    shell = Obj()
    shell.patch("Cornea", radial_patch(0.0001, 0.92, 12, lambda r: 0.16 * (1 - (r / 0.92) ** 2)))
    shell.write(out / "SM_NPREyeShell.obj")


if __name__ == "__main__":
    build(Path(sys.argv[1]))
