"""Summarize pixels from the reference character's original and adapted captures."""
import json
from pathlib import Path
import statistics
import sys

from PIL import Image, ImageChops, ImageDraw, ImageStat


def marker(image, rectangle, predicate):
    x0, y0, x1, y1 = rectangle
    colors = image.load()
    points = [(x, y) for y in range(y0, y1) for x in range(x0, x1) if predicate(*colors[x, y])]
    return {"pixels": len(points), "center": [round(statistics.mean(axis), 2) for axis in zip(*points)]}


def build(source, destination):
    data = json.loads((source / "Captures.json").read_text(encoding="utf-8"))
    if data["status"] != "captured":
        raise RuntimeError(data.get("error", data["status"]))
    assert data["source_shadow_preserved"] and data["source_highlight_pom_preserved"]
    assert data["iris"].endswith("T_actor_chen_iris_01_D")
    assert data["depth_texture"].endswith("T_Eye") and data["depth_channel"] == "G"
    modes = ("Source", "Flat", "Parallax", "Refracted", "POM")
    angles = (-40, 0, 40)
    rows = {angle: [] for angle in angles}
    sheet = Image.new("RGB", (1536, 6 * 270), "#171c24")
    draw = ImageDraw.Draw(sheet)
    for row, yaw in enumerate(angles):
        baseline = None
        for index, mode in enumerate(modes):
            image = Image.open(source / f"{mode}_{yaw:+d}_AA2.png").convert("RGB")
            assert image.size == (768, 512)
            assert sum(ImageStat.Stat(image).mean) > 20
            if baseline is None:
                baseline = image
            diff = ImageChops.difference(baseline, image)
            rows[yaw].append({
                "mode": mode, "full_frame_rgb_mae": [round(v, 2) for v in ImageStat.Stat(diff).mean],
                "eye_strip_rgb_mae": [round(v, 2) for v in ImageStat.Stat(diff.crop((110, 160, 655, 313))).mean],
            })
            if yaw == 0:
                for eye, crop in (("left_image", (175, 206, 270, 285)), ("right_image", (492, 203, 585, 294))):
                    rows[yaw][-1][eye] = {
                        "red_pupil": marker(image, crop, lambda r, g, b: r > 115 and g < r * 0.40 and b < r * 0.58),
                        "warm_glint": marker(image, crop, lambda r, g, b: r > 195 and g > 180 and b > 115),
                    }
            x = 512 * (index % 3)
            y = (row * 2 + index // 3) * 270
            draw.text((x + 8, y + 4), f"{mode}  {yaw:+d} deg", fill="white")
            strip = image.crop((80, 100, 688, 386))
            sheet.paste(strip.resize((512, 241), Image.Resampling.LANCZOS), (x, y + 22))
    destination.mkdir(parents=True, exist_ok=True)
    sheet.save(destination / "ReferenceReuse.png", optimize=True)
    data["comparison"] = rows
    (destination / "CharacterReadback.json").write_text(json.dumps(data, indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    build(Path(sys.argv[1]), Path(sys.argv[2]))
