"""Archive original UE readbacks and calculate reproducible display-space deltas."""
from pathlib import Path
import csv
import hashlib
import json
import shutil
import sys

from PIL import Image, ImageChops, ImageDraw, ImageStat

PAIRS = {'KKOffBack': 'LightBack', 'MatCapOffYaw': 'YawPlus45', 'ChildYaw45': 'YawPlus45',
         'KKLightDriveSideOff': 'KKLightDriveSide', 'TemporalChild': 'TemporalBase',
         'KKLightDriveBack': 'LightBack'}
ROIS = {'hair_window': (198, 127, 580, 345), 'upper_face_window': (254, 310, 510, 435)}


def delta(a, b, region):
    diff = ImageChops.difference(a.crop(region), b.crop(region))
    mae = sum(ImageStat.Stat(diff).mean) / 3
    pixels = list(diff.get_flattened_data() if hasattr(diff, 'get_flattened_data') else diff.getdata())
    pct = 100 * sum(max(pixel) >= 4 for pixel in pixels) / len(pixels)
    return [round(mae, 4), round(pct, 3)]


def main(source, dest):
    report = json.loads((source / 'Captures.json').read_text(encoding='utf-8'))
    assert report['status'] == 'complete'
    dest.mkdir(parents=True, exist_ok=True)
    images = {}
    for entry in report['captures']:
        file = source / entry['image']
        images[entry['name']] = Image.open(file).convert('RGB')
        assert images[entry['name']].size == tuple(report['resolution'])
        entry['sha256'] = hashlib.sha256(file.read_bytes()).hexdigest()
        shutil.copyfile(file, dest / file.name)
    report['roi_xyxy_exclusive'] = ROIS
    (dest / 'Captures.json').write_text(json.dumps(report, indent=2), encoding='utf-8')
    with (dest / 'Deltas.csv').open('w', newline='', encoding='utf-8') as file:
        writer = csv.writer(file)
        writer.writerow(['case', 'reference', 'hair_rgb_mae', 'hair_pixels_ge4_pct',
                         'upper_face_rgb_mae', 'upper_face_pixels_ge4_pct'])
        for name, image in images.items():
            reference = PAIRS.get(name, 'Base')
            writer.writerow([name, reference, *delta(image, images[reference], ROIS['hair_window']),
                             *delta(image, images[reference], ROIS['upper_face_window'])])
    w, h = 205, 225
    sheet = Image.new('RGB', (w * 6, h * ((len(images) + 5)//6)), '#222222')
    pen = ImageDraw.Draw(sheet)
    for i, (name, image) in enumerate(images.items()):
        x, y = i % 6 * w, i // 6 * h
        sheet.paste(image.resize((201, 201)), (x + 2, y + 2))
        pen.text((x + 4, y + 205), name, fill='white')
    sheet.save(dest / 'Overview.jpg', quality=89)


if __name__ == '__main__':
    main(*map(Path, sys.argv[1:]))
