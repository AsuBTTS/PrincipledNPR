"""Cross-check package links, profile metadata and Blueprint parameters using UE reflection."""
import hashlib
import json
import traceback
from pathlib import Path

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
out = project/'Saved/FaceResearch'
reg = u.AssetRegistryHelpers.get_asset_registry()
reg.wait_for_completion()
root = '/Game/EndfieldRender/'
character = root+'Character/'
opts = u.AssetRegistryDependencyOptions(include_hard_package_references=True,include_soft_package_references=True)
paths = [str(x.package_name) for x in reg.get_assets_by_path(root.rstrip('/'),recursive=True)
         if any(s in str(x.asset_name).lower() for s in ('face','bp_render_show','mpc_render','bp_pointlight'))]
result = {'referencers':{},'graph_reads':{},'dependencies':{},'sha256':{}}
for path in paths:
    result['referencers'][path] = sorted(map(str,reg.get_referencers(path,opts) or []))
    result['dependencies'][path] = sorted(map(str,reg.get_dependencies(path,opts) or []))
    file = (project/'Content'/path[6:]).with_suffix('.uasset')
    if file.is_file():
        result['sha256'][file.relative_to(project).as_posix()] = hashlib.sha256(file.read_bytes()).hexdigest()
graphs = {}
for path in (character+'BP_Render_Show',character+'Blueprints/BP_PointLight'):
    bp = u.load_asset(path)
    for name in ('UserConstructionScript','EventGraph'):
        graph = u.BlueprintEditorLibrary.find_graph(bp,name)
        if graph:
            graphs[graph.get_path_name()] = []
# EdGraph.Nodes is protected. Reflect loaded graph-owned UObjects instead.
node_class = u.load_class(None,'/Script/Engine.EdGraphNode')
assert node_class,'EdGraphNode class unavailable'
for obj in u.ObjectIterator(node_class):
    name = u.SystemLibrary.get_object_name(obj)
    if not name.startswith(('K2Node_','EdGraphNode_')):
        continue
    owner = obj.get_outer()
    if not owner or owner.get_path_name() not in graphs:
        continue
    item = {'name':name,'class':obj.get_class().get_name()}
    for key in ('function_reference','variable_reference','custom_function_name','node_comment'):
        try:
            val = obj.get_editor_property(key)
            if val:
                item[key] = str(val)
                if key.endswith('_reference'):
                    for field in ('member_name','member_parent','self_context'):
                        try:
                            member = val.get_editor_property(field)
                            item[key+'_'+field] = member.get_path_name() if isinstance(member,u.Object) else str(member)
                        except Exception:
                            pass
        except Exception:
            pass
    graphs[owner.get_path_name()].append(item)
result['graph_reads'] = {path:sorted(nodes,key=lambda n:n['name']) for path,nodes in graphs.items()}
collection = u.load_asset(character+'Common/Materials/MaterialTools/MPC_Render')
try:
    result['mpc_vector_names'] = [str(x.get_editor_property('parameter_name'))
                                 for x in collection.get_editor_property('vector_parameters')]
except Exception as exc:
    result['mpc_read_error'] = str(exc)
profile = u.load_asset(character+'Common/Materials/SP_Common_Skin')
try:
    settings = profile.get_editor_property('settings')
    result['profile'] = {key:str(settings.get_editor_property(key)) for key in
                         ('enable_burley','mean_free_path_distance','mean_free_path_color','world_unit_scale',
                          'surface_albedo','scatter_radius')}
except Exception:
    result['profile_read_error'] = traceback.format_exc()
(out/'References.json').write_text(json.dumps(result,indent=2,ensure_ascii=False),encoding='utf-8')

