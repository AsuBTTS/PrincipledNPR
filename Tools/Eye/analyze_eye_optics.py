"""Summarize the UE Eye optics probe, keeping analytic and image checks visible."""
import json
from pathlib import Path
import sys

from PIL import Image, ImageDraw


def centroid(image, test):
    points = [
        (x, y) for y in range(175, 337) for x in range(140, 372)
        if test(image.getpixel((x, y)))
    ]
    if not points:
        raise RuntimeError("Expected probe marker is missing")
    return [round(sum(point[axis] for point in points) / len(points), 3) for axis in (0, 1)]


def analyze(source, destination):
    meta = json.loads((source / "Captures.json").read_text())
    if meta["status"] != "captured" or len(meta["captures"]) != 34:
        raise RuntimeError("Expected 34 completed UE captures")
    destination.mkdir(parents=True, exist_ok=True)
    rows = []
    variants = ["flat", "zero", "straight", "ior_one", "refracted", "pom"]
    angles = [-40, 0, 40]
    sheet = Image.new("RGB", (len(variants) * 256, len(angles) * 282), "#151a22")
    draw = ImageDraw.Draw(sheet)
    for yi, angle in enumerate(angles):
        for xi, variant in enumerate(variants):
            name = f"{variant}_{angle:+d}"
            im = Image.open(source / f"{name}.png").convert("RGB")
            # The on-plane central rectangle stays within the silhouette for this subset.
            pupil = centroid(im, lambda rgb: max(rgb) < 15)
            highlight = centroid(im, lambda rgb: min(rgb) > 155)
            rows.append(dict(mode=variant, yaw=angle, pupil_px=pupil, highlight_px=highlight))
            draw.text((xi * 256 + 10, yi * 282 + 7), f"{variant}  yaw {angle:+d}", fill="white")
            sheet.paste(im.resize((256, 256), Image.Resampling.LANCZOS), (xi * 256, yi * 282 + 26))
    get = {(r["mode"], r["yaw"]): r for r in rows}
    for angle in angles:
        flat = get["flat", angle]
        straight = get["straight", angle]
        zero = get["zero", angle]
        matched = get["ior_one", angle]
        assert abs(flat["pupil_px"][0] - zero["pupil_px"][0]) < 0.20
        assert abs(straight["pupil_px"][0] - matched["pupil_px"][0]) < 0.20
        # LDR marker intensity includes the moving iris beneath it.
        assert all(abs(get[variant, angle]["highlight_px"][0] - flat["highlight_px"][0]) < 1.25
                   for variant in variants)
        if angle:
            refraction = get["refracted", angle]
            straight_shift = straight["pupil_px"][0] - flat["pupil_px"][0]
            refracted_shift = refraction["pupil_px"][0] - flat["pupil_px"][0]
            assert straight_shift * angle < 0
            assert refracted_shift * angle < 0 and abs(refracted_shift) < abs(straight_shift)

    (destination / "Readback.json").write_text(
        json.dumps({"source_metadata": meta, "markers": rows}, indent=2) + "\n", encoding="utf-8"
    )
    sheet.save(destination / "Comparison.png", optimize=True)


if __name__ == "__main__":
    analyze(Path(sys.argv[1]), Path(sys.argv[2]))
