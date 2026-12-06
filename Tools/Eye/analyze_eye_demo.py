"""Summarize successful production Eye captures without overwriting source readbacks."""
import csv
from datetime import datetime
import json
from pathlib import Path
import re
import statistics
import sys

from PIL import Image, ImageChops, ImageDraw, ImageStat


def measure_fps_charts(root, started):
    records = []
    for html in sorted((root / "Profiling" / "FPSChartStats").rglob("EyeCost_*-FPS-WindowsEditor.html")):
        match = re.search(r"EyeCost_(flat|parallax|refracted|pom|geometry)_(93|180)_([01])", html.name)
        if not match:
            continue
        if html.stat().st_mtime < started:
            continue
        with (html.parent / "L_NPREye_Demo-FPS-WindowsEditor.csv").open(encoding="utf-8-sig") as stream:
            lines = list(stream)
        frame_header = next(i for i, line in enumerate(lines) if line.startswith("Time (sec),"))
        reader = csv.DictReader(lines[frame_header:])
        samples = [float(row[" GPU (ms)"]) for row in reader if row.get(" GPU (ms)") and float(row[" GPU (ms)"]) > 0]
        if samples:
            records.append(dict(model=match[1], distance_cm=int(match[2]), repeat=int(match[3]),
                                frames=len(samples), median_gpu_frame_ms=round(statistics.median(samples), 3),
                                mean_gpu_frame_ms=round(statistics.mean(samples), 3)))
    return records


def iris_centroid(image):
    blue = [(x, y) for y in range(100, 540) for x in range(100, 540)
            if (pixel := image.getpixel((x, y)))[2] - pixel[0] > 28 and pixel[2] > 75]
    assert len(blue) > 500, "No visible iris in GPU readback"
    return [round(statistics.mean(axis), 2) for axis in zip(*blue)]


def build(saved, output):
    source = saved / "EyeDemoGPU"
    data = json.loads((source / "Captures.json").read_text())
    assert data["status"] == "captured", data.get("error")
    assert len(data["reopened_mids"]) == 5
    models = ("flat", "parallax", "refracted", "pom", "geometry")
    angles = (-40, 0, 40)
    size = 256
    row_size = 278
    sheet = Image.new("RGB", (size * len(models), row_size * len(angles)), "#171c24")
    draw = ImageDraw.Draw(sheet)
    centroids = {}
    for y, yaw in enumerate(angles):
        for x, model in enumerate(models):
            image = Image.open(source / f"{model}_{yaw:+d}_{0:+d}_93_L0_AA2.png").convert("RGB")
            center_pixels = list(image.crop((180, 180, 460, 460)).getdata())
            lit_pixels = sum(max(rgb) >= 25 for rgb in center_pixels)
            assert lit_pixels > 500, (model, yaw, lit_pixels)
            centroids.setdefault(model, {})[yaw] = iris_centroid(image)
            draw.text((x * size + 10, y * row_size + 4), f"{model}  {yaw:+d} deg", fill="white")
            sheet.paste(image.resize((size, size), Image.Resampling.LANCZOS), (x * size, y * row_size + 22))
    output.mkdir(parents=True, exist_ok=True)
    data["whole_frame_cost"] = measure_fps_charts(saved, datetime.fromisoformat(data["run_started_utc"]).timestamp())
    assert len(data["whole_frame_cost"]) == 20, "Missing FPS readbacks for current run"
    data["iris_color_centroids_px"] = centroids
    lateral_shift = {model: view[40][0] - view[-40][0] for model, view in centroids.items()}
    assert (lateral_shift["parallax"] - lateral_shift["flat"]) * lateral_shift["geometry"] > 0, (
        "The approximate and physical recess should move the same way", lateral_shift
    )
    data["visible_iris_pixels_at_60_degrees"] = {}
    for model in models:
        counts = []
        for yaw in (-60, 60):
            image = Image.open(source / f"{model}_{yaw:+d}_+0_93_L0_AA2.png").convert("RGB")
            counts.append(sum(blue - red > 28 and blue > 75 for red, _, blue in image.getdata()))
        assert min(counts) > 500, (model, counts)
        data["visible_iris_pixels_at_60_degrees"][model] = counts
    lit = Image.open(source / "parallax_+0_+0_93_L0_AA2.png").convert("RGB")
    changed_light = Image.open(source / "parallax_+0_+0_93_L1_AA2.png").convert("RGB")
    light_delta = ImageChops.difference(lit, changed_light).crop((120, 120, 520, 520))
    data["fixed_camera_directional_light_rgb_mae"] = [round(v, 2) for v in ImageStat.Stat(light_delta).mean]
    sheet.save(output / "GeometryComparison.png", optimize=True)
    (output / "EyeDemoReadback.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")
    print(f"Verified 15 montage frames from {len(data['cases'])} UE captures and found {len(data['whole_frame_cost'])} FPS charts.")


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]))
