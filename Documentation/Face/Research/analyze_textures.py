"""Summarize original exported texture bytes, independent of GPU sampling."""
import hashlib
import json
from pathlib import Path
import sys

from PIL import Image, ImageDraw


def main(source, out):
    data = {}
    textures = sorted(source.glob('*.png'))
    assert len(textures) == 9
    sheet = Image.new('RGB', (940, len(textures)*153), '#262628')
    pen = ImageDraw.Draw(sheet)
    for i, file in enumerate(textures):
        original = Image.open(file)
        converted = original.convert('RGBA')
        stats = {}
        for key, image in zip('RGBA', converted.split()):
            hist = image.histogram()
            total = sum(hist)
            stats[key] = {'range': list(image.getextrema()), 'mean': round(sum(v*c for v,c in enumerate(hist))/total, 4),
                          'at_0_pct': round(100*hist[0]/total, 4), 'at_255_pct': round(100*hist[255]/total, 4)}
        data[file.stem] = {'mode': original.mode, 'size': list(original.size), 'channels': stats,
                           'source_png_sha256': hashlib.sha256(file.read_bytes()).hexdigest()}
        y = i*153
        for n, (name,image) in enumerate(zip(('RGB','R','G','B','A'), [converted.convert('RGB'), *converted.split()])):
            preview = image.convert('RGB')
            preview.thumbnail((168,117))
            sheet.paste(preview,(n*187+7,y+16))
            pen.text((n*187+7,y+135),name,fill='white')
        pen.text((7,y+2),file.stem,fill='white')
    (out/'TextureChannels.json').write_text(json.dumps(data,indent=2),encoding='utf-8')
    sheet.save(out/'TextureChannels.jpg',quality=88)


if __name__ == '__main__':
    main(*map(Path,sys.argv[1:]))

