"""Extract the real Chen LOD0 face UV chart and two controlled mesh variants with Blender."""
import hashlib
import json
from pathlib import Path
import re
import sys

import bpy
import numpy as np
from mathutils import Vector

source, out = map(Path,sys.argv[-2:])
out.mkdir(parents=True,exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=str(source))
mesh = next(ob for ob in bpy.data.objects if ob.type=='MESH' and 'SKM_Chen' in ob.name)
data = mesh.data
slot = next(i for i,s in enumerate(mesh.material_slots) if s.name=='MI_Chen_Face')
weights = {g.index:g.name for g in mesh.vertex_groups}
local = []
jaw_amount = []
for v in data.vertices:
    q = mesh.matrix_world @ v.co
    local.append(Vector((q.x,q.z-1.528,-q.y)))
    jaw_amount.append(sum(g.weight*(1 if weights[g.group].lower() in ('jawjoint','facemdjawdnjoint') else .68)
                          for g in v.groups if re.match(r'lip.*dn.*joint$',weights[g.group],re.I)
                          or weights[g.group].lower() in ('jawjoint','facemdjawdnjoint')))
basis = mesh.matrix_world.to_3x3().inverted().transposed()
uv = data.uv_layers[0].data
data.calc_loop_triangles()
result = {key:[] for key in ('Neutral','Narrow','Jaw')}
affected = set()
for tri in data.loop_triangles:
    if data.polygons[tri.polygon_index].material_index!=slot:
        continue
    pos = [local[v].copy() for v in tri.vertices]
    jaw = [q+Vector((0,-.009*jaw_amount[v],-.002*jaw_amount[v])) for q,v in zip(pos,tri.vertices)]
    for v in tri.vertices:
        if jaw_amount[v]>1e-4:
            affected.add(v)
    base_n = (pos[1]-pos[0]).cross(pos[2]-pos[0]).normalized()
    jaw_n = (jaw[1]-jaw[0]).cross(jaw[2]-jaw[0]).normalized()
    rot = base_n.rotation_difference(jaw_n) if base_n.length and jaw_n.length else None
    for k,loop_i in enumerate(tri.loops):
        normal = basis @ data.corner_normals[loop_i].vector
        n = Vector((normal.x,normal.z,-normal.y)).normalized()
        uv0 = tuple(uv[loop_i].uv)
        result['Neutral'].append((*pos[k],*n,*uv0))
        q = pos[k]
        narrow = Vector((n.x/.79,n.y,n.z)).normalized()
        result['Narrow'].append((q.x*.79,q.y,q.z,*narrow,*uv0))
        result['Jaw'].append((*jaw[k],*(rot @ n if rot else n),*uv0))
arrays = {k:np.asarray(rows,dtype='f4') for k,rows in result.items()}
assert len(arrays['Neutral'])==8400 and affected
np.savez_compressed(out/'ChenMesh.npz',**arrays)
(out/'ChenMesh.json').write_text(json.dumps({
    'source':'SKM_Chen LOD0 / MI_Chen_Face, slot 6',
    'fbx_sha256':hashlib.sha256(source.read_bytes()).hexdigest(),
    'triangles':len(arrays['Neutral'])//3,'jaw_vertices_with_weights':len(affected),
    'jaw_max_vertex_translation_mm':round(float(np.max(np.linalg.norm(arrays['Jaw'][:,:3]-arrays['Neutral'][:,:3],axis=1))*1000),4),
    'columns':['right_m','up_m','front_m','normal_R','normal_U','normal_F','uv0_u','uv0_v'],
    'head_calibration':'Blender world (X,Z-1.528,-Y) in meters, right/up/front',
    'variants':{'Neutral':'original mesh corner normals and UV0','Narrow':'width × 0.79, inverse-transpose normals',
                'Jaw':'existing jaw/lower-lip skin weights with controlled effective joint translations'}
},indent=2)+'\n',encoding='utf-8')
