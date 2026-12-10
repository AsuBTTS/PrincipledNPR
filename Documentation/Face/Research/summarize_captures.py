"""Archive raw UE PNGs, render a contact sheet, and measure fixed display-space regions."""
import csv
import hashlib
import json
from pathlib import Path
import shutil
import sys

from PIL import Image,ImageChops,ImageDraw,ImageStat

ROIS = {'skin_center':(253,318,389,404),'face_upper':(210,225,432,316)}
PAIRS = {'SunFrontL2':'SunFront','SunFrontR2':'SunFront','SunFrontL15':'SunFront','SunFrontR15':'SunFront',
         'SunL45':'SunFront','SunR45':'SunFront','SunL90':'SunFront','SunR90':'SunFront','SunTop':'SunFront',
         'SunBelow':'SunFront','SunBack':'SunFront','GeometryNativeSide':'GeometryNative',
         'HeadLeft':'PoseFront','HeadRight':'PoseFront','PoseSide':'PoseFront',
         'HeadLeftLightMatched':'HeadLeft','HeadLeftSide':'HeadLeft','JawOpenSide':'PoseSide'}


def difference(a,b,region):
    diff = ImageChops.difference(a.crop(region),b.crop(region))
    values = list(diff.get_flattened_data() if hasattr(diff,'get_flattened_data') else diff.getdata())
    return [round(sum(ImageStat.Stat(diff).mean)/3,5),
            round(100*sum(max(pixel)>=4 for pixel in values)/len(values),4)]


def main(source,out,cases):
    wanted = json.loads(cases.read_text(encoding='utf-8-sig'))
    report = json.loads((source/'Captures.json').read_text(encoding='utf-8'))
    assert report['status']=='complete'
    entries = {entry['name']:entry for entry in report['captures']}
    report['captures'] = [entries[case['name']] for case in wanted]
    if any('pose' in case for case in wanted):
        assert all(entries[case['name']]['effective_pose']==case.get('pose','Original') for case in wanted)
    else:
        report.pop('pose_method',None)
        report.pop('pose_errors',None)
    out.mkdir(parents=True,exist_ok=True)
    images = {}
    for entry in report['captures']:
        file = source/entry['image']
        images[entry['name']] = Image.open(file).convert('RGB')
        assert images[entry['name']].size==tuple(report['resolution'])
        entry['sha256'] = hashlib.sha256(file.read_bytes()).hexdigest()
        shutil.copyfile(file,out/file.name)
    report['statistic_rois_xyxy_exclusive'] = ROIS
    (out/'Captures.json').write_text(json.dumps(report,indent=2),encoding='utf-8')
    default = next(iter(images))
    with (out/'Deltas.csv').open('w',encoding='utf-8',newline='') as file:
        writer = csv.writer(file)
        writer.writerow(['case','reference','skin_center_rgb_mae','skin_center_ge4_pct',
                         'upper_face_rgb_mae','upper_face_ge4_pct'])
        for name,image in images.items():
            reference = PAIRS.get(name,default)
            writer.writerow([name,reference,*difference(image,images[reference],ROIS['skin_center']),
                             *difference(image,images[reference],ROIS['face_upper'])])
        if 'SunFrontL2' in images:
            a,b = images['SunFrontL2'],images['SunFrontR2']
            writer.writerow(['SunFrontL2','SunFrontR2',*difference(a,b,ROIS['skin_center']),
                             *difference(a,b,ROIS['face_upper'])])
    width,height = 166,189
    sheet = Image.new('RGB',(width*6,height*((len(images)+5)//6)),'#242424')
    pen = ImageDraw.Draw(sheet)
    for index,(name,image) in enumerate(images.items()):
        x,y = index%6*width,index//6*height
        sheet.paste(image.resize((162,162)),(x+2,y+2))
        pen.text((x+4,y+167),name,fill='white')
    sheet.save(out/'Overview.jpg',quality=90)


if __name__=='__main__':
    main(*map(Path,sys.argv[1:]))
