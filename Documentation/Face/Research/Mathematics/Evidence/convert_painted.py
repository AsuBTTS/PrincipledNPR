"""Convert hand-painted masks into signed UV distances and ordered horizontal thresholds."""
import argparse
import json
from pathlib import Path

import numpy as np
from PIL import Image
from scipy.ndimage import distance_transform_edt


def read_mask(file):
    return np.asarray(Image.open(file).convert('L'))>=128


def distance(mask,domain,limit):
    h,w=mask.shape
    lit=mask&domain
    dark=~mask&domain
    if not np.any(lit):return np.full(mask.shape,-limit,dtype='f4')
    if not np.any(dark):return np.full(mask.shape,limit,dtype='f4')
    metric=(1/h,1/w)
    return np.clip(distance_transform_edt(~dark,sampling=metric)-distance_transform_edt(~lit,sampling=metric),
                   -limit,limit).astype('f4')


def threshold(masks,angles,domain):
    assert angles[0]==0 and angles[-1]==180 and np.all(np.diff(angles)>0)
    nonmonotone=np.any(~masks[:-1]&masks[1:],axis=0)&domain
    first=np.argmax(~masks,axis=0)
    prior=angles[np.maximum(first-1,0)]
    values=((angles[first]+prior)/360).astype('f4')
    values[np.all(masks,axis=0)]=1
    nearest=distance_transform_edt(~domain,return_distances=False,return_indices=True)
    return values[nearest[0],nearest[1]],int(nonmonotone.sum())


def main(args):
    data=json.loads(args.manifest.read_text(encoding='utf-8'))
    parent=args.manifest.parent
    mask_exist='domain' in data
    output={}
    report={}
    for side in ('left','right'):
        keys=data[side]
        deg=np.asarray([item['angle'] for item in keys])
        masks=np.stack([read_mask(parent/item['mask']) for item in keys])
        domain=read_mask(parent/data['domain']) if mask_exist else np.ones_like(masks[0])
        assert domain.any() and masks.shape[1:]==domain.shape
        tau,n=threshold(masks,deg,domain)
        output.update({side+'_threshold':tau,side+'_angle_deg':deg,
                       side+'_sdf_uv':np.stack([distance(m,domain,args.limit) for m in masks])})
        report[side]={'valid_texels':int(domain.sum()),'nonmonotone_texels':n}
    args.output.parent.mkdir(parents=True,exist_ok=True)
    np.savez_compressed(args.output,**output)
    args.output.with_suffix('.json').write_text(json.dumps(report,indent=2)+'\n',encoding='utf-8')


if __name__=='__main__':
    p=argparse.ArgumentParser(description=__doc__)
    p.add_argument('manifest',type=Path)
    p.add_argument('output',type=Path)
    p.add_argument('--limit',type=float,default=.11)
    args=p.parse_args()
    if not 0<args.limit<=.5:p.error('--limit must be in (0, 0.5]')
    main(args)
