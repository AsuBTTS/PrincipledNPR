import bpy, collections, json, sys
from pathlib import Path
out=Path(sys.argv[-1])
bpy.ops.object.select_all(action='SELECT')
bpy.ops.object.delete(use_global=False)
bpy.ops.import_scene.fbx(filepath=str(out/'SKM_Chen.fbx'))
result=[]
for obj in bpy.context.scene.objects:
    if obj.type!='MESH': continue
    for i,slot in enumerate(obj.material_slots):
        polys=[p for p in obj.data.polygons if p.material_index==i]
        if slot.name not in {'MI_Chen_Hair','MI_Chen_Hair_Inst','MI_Hair_Shadow'}:
            result.append({'object':obj.name,'slot':slot.name,'polygons':len(polys)})
            continue
        # Weld by object-space position for connectivity, since asset export can split seams.
        coords={v.index:tuple(round(c,5) for c in v.co) for v in obj.data.vertices}
        graph=collections.defaultdict(set)
        for p in polys:
            vs=[coords[v] for v in p.vertices]
            for v in vs:
                graph[v].update(vs)
        sizes=[]
        visited=set()
        for seed in graph:
            if seed in visited:continue
            q=[seed]
            group=set()
            while q:
                v=q.pop()
                if v in visited:continue
                visited.add(v)
                group.add(v)
                q.extend(graph[v]-visited)
            members=[obj.data.vertices[v] for v in set(i for p in polys for i in p.vertices) if coords[v] in group]
            weights=collections.Counter()
            for v in members:
                for g in v.groups:
                    weights[obj.vertex_groups[g.group].name]+=g.weight
            bounds=[[round(min(v.co[a] for v in members),5), round(max(v.co[a] for v in members),5)] for a in range(3)]
            island_polys=[p for p in polys if coords[p.vertices[0]] in group]
            edges=collections.Counter(tuple(sorted((coords[a],coords[b]))) for p in island_polys for a,b in p.edge_keys)
            uv_layer=obj.data.uv_layers.active
            uv=[uv_layer.data[l].uv for p in island_polys for l in p.loop_indices]
            uv_bounds=[[round(min(v[i] for v in uv),5),round(max(v[i] for v in uv),5)] for i in range(2)]
            sizes.append({'welded_vertices':len(group),'triangles':len(island_polys),'boundary_edges':sum(count==1 for count in edges.values()),'uv0_bounds_in_blender':uv_bounds,'fbx_object_local_xyz_bounds':bounds,'vertex_group_total_weights':{k:round(v,2) for k,v in weights.most_common(14)}})
        result.append({'object':obj.name,'slot':slot.name,'polygons':len(polys),'islands':sizes})
(out/'mesh-analysis.json').write_text(json.dumps(result,indent=2),encoding='utf-8')
