"""Bake signed UV shadow distances from a procedural heightfield under known directions."""
from pathlib import Path
import sys

import numpy as np
from scipy.ndimage import distance_transform_edt, map_coordinates

SIZE = 160
YAWS = np.array([-135,-90,-45,0,45,90,135])
PITCHES = np.array([-45,0,45])
FORMS = ('Neutral','Broad','JawOpen')
AXIS = (np.arange(SIZE)+0.5)*2/SIZE-1
X,Y = np.meshgrid(AXIS,AXIS)


def gaussian(x, y, cx, cy, wx, wy):
    return np.exp(-((x-cx)/wx)**2-((y-cy)/wy)**2)


def surface(form):
    width = .81 if form=='Broad' else .70
    jaw = -.15 if form=='JawOpen' else -.06
    domain = (X/width)**2+((Y-jaw)/.89)**2<1
    profile = .30*np.sqrt(np.maximum(.02,1-(X/.95)**2-(Y/1.0)**2))
    relief = .15*gaussian(X,Y,0,.03,.12,.32)+.15*gaussian(X,Y,0,-.08,.18,.12)
    relief -= .075*(gaussian(X,Y,-.32,.22,.19,.12)+gaussian(X,Y,.32,.22,.19,.12))
    relief += .065*(gaussian(X,Y,-.41,-.08,.30,.21)+gaussian(X,Y,.36,-.10,.25,.20))
    relief += .045*gaussian(X,Y,0,-.38,.27,.09)
    relief -= (.125 if form=='JawOpen' else .022)*gaussian(X,Y,0,-.43,.20,.115)
    return np.where(domain,profile+relief,-2),domain


def bake_mask(form, yaw, pitch):
    z,domain = surface(form)
    yaw,pitch = np.radians([yaw,pitch])
    ray = np.array([np.sin(yaw)*np.cos(pitch),np.sin(pitch),np.cos(yaw)*np.cos(pitch)])
    if ray[2]<-.22:
        return np.zeros_like(domain)
    sample_y,sample_x = np.indices(z.shape,dtype=np.float64)
    shadow = np.zeros_like(domain)
    for distance in np.linspace(.028,.63,25):
        xy = [sample_y + distance*ray[1]*SIZE/2,sample_x + distance*ray[0]*SIZE/2]
        sample = map_coordinates(z,xy,order=1,mode='constant',cval=-2,prefilter=False)
        shadow |= sample > z + distance*ray[2]+.009
    dzdy,dzdx = np.gradient(z,2/SIZE)
    facing = (ray[2]-dzdx*ray[0]-dzdy*ray[1])/np.sqrt(1+dzdx**2+dzdy**2)
    return domain & ~shadow & (facing>.14)


def signed_uv(mask):
    if not np.any(mask):
        return np.full(mask.shape,-.14,dtype=np.float32)
    d = (distance_transform_edt(mask)-distance_transform_edt(~mask))/SIZE
    return np.clip(d,-.14,.14).astype(np.float32)


def build():
    return {form:np.stack([signed_uv(bake_mask(form,y,p)) for p in PITCHES for y in YAWS])
            for form in FORMS}


if __name__=='__main__':
    destination = Path(sys.argv[1])
    destination.parent.mkdir(parents=True,exist_ok=True)
    np.savez_compressed(destination,yaws=YAWS,pitches=PITCHES,**build())
