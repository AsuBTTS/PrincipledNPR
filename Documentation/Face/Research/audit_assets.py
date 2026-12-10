"""Read material graphs, instance data, scene bindings and texture sources from saved assets."""
import hashlib
import json
import re
import traceback
from pathlib import Path

import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
out = project / 'Saved/FaceResearch'
out.mkdir(parents=True, exist_ok=True)
source = out / 'Source'
source.mkdir(exist_ok=True)
root = '/Game/EndfieldRender/'
common = root + 'Character/Common/'
chen = root + 'Character/Qianyu/'
folder = 'Materials/'
paths = [common + folder + name for name in ('M_Common_Face', 'MI_Hair_Shadow')]
paths += [chen + folder + name for name in ('MI_Chen_Face', 'MI_Chen_Face_Inst', 'MI_Chen_Face_Inst1')]
report = {'engine': u.SystemLibrary.get_engine_version(), 'textures': {}, 'scene': [],
          'sha256': {}, 'materials': {}, 'collections': {}, 'blueprints': {}, 'exports': {}}
registry = u.AssetRegistryHelpers.get_asset_registry()


def value(obj, name):
    try:
        item = obj.get_editor_property(name)
        return item.get_path_name() if isinstance(item,u.Object) else str(item)
    except Exception:
        return None


def record_hash(path):
    if path.startswith('/Game/'):
        for ext in ('.uasset', '.umap'):
            file = (project / 'Content' / path[6:]).with_suffix(ext)
            if file.is_file():
                report['sha256'][file.relative_to(project).as_posix()] = hashlib.sha256(file.read_bytes()).hexdigest()


def dependencies_in(raw):
    return set(re.findall(r"(/Game/EndfieldRender/[\w/]+)\.[\w]+", raw))


def inspect_asset(path):
    mat = u.load_asset(path)
    assert mat, path
    raw = u.NPROutlineEditorLibrary.audit_material(mat)
    (out / (mat.get_name()+'.txt')).write_text(raw, encoding='utf-8')
    record_hash(path)
    details = {k:value(mat,k) for k in ('parent','blend_mode','shading_model','material_domain','two_sided',
               'opacity_mask_clip_value','subsurface_profile','tangent_space_normal')}
    if isinstance(mat,u.MaterialInstanceConstant):
        override = mat.get_editor_property('base_property_overrides')
        details['overrides'] = {k:value(override,k) for k in ('override_shading_model','shading_model',
                    'override_blend_mode','blend_mode','override_opacity_mask_clip_value','opacity_mask_clip_value')}
    report['materials'][mat.get_name()] = details
    return dependencies_in(raw)


try:
    dependencies = set()
    for path in paths:
        dependencies.update(inspect_asset(path))
    carrier = u.new_object(u.Material, name='FaceLayerAuditCarrier')
    for path in sorted(dependencies.copy()):
        if '/MaterialLayers/' not in path:
            continue
        layer = u.load_asset(path)
        call = u.MaterialEditingLibrary.create_material_expression(carrier, u.MaterialExpressionMaterialFunctionCall, 0, 0)
        call.set_editor_property('material_function', layer)
    layers_raw = u.NPROutlineEditorLibrary.audit_material(carrier)
    (out / 'Layers.txt').write_text(layers_raw, encoding='utf-8')
    dependencies.update(dependencies_in(layers_raw))
    assets = registry.get_assets_by_path(root.rstrip('/'), recursive=True)
    for asset in assets:
        name = str(asset.asset_name)
        path = str(asset.package_name)
        asset_class = str(asset.asset_class_path.asset_name)
        if 'face' in name.lower() and asset_class == 'Texture2D':
            dependencies.add(path)
        if asset_class in ('Blueprint','AnimBlueprint','ControlRigBlueprint','AnimSequence','PoseAsset','LevelSequence'):
            report['blueprints'][path] = asset_class
    for path in sorted(dependencies):
        record_hash(path)
        obj = u.load_asset(path)
        if isinstance(obj, u.Texture2D):
            details = {k:value(obj,k) for k in ('srgb','compression_settings','address_x','address_y',
                        'filter','lod_group','mip_gen_settings','flip_green_channel')}
            details['size'] = [obj.blueprint_get_size_x(), obj.blueprint_get_size_y()]
            report['textures'][path] = details
            if isinstance(obj,u.CurveLinearColorAtlas) or 'HDR' in (details['compression_settings'] or ''):
                continue
            task = u.AssetExportTask()
            task.object, task.automated, task.prompt = obj, True, False
            task.filename = str(source / (obj.get_name() + '.png'))
            report['exports'][path] = {'success':u.Exporter.run_asset_export_task(task), 'errors':list(task.errors)}
        elif isinstance(obj,u.MaterialParameterCollection):
            report['collections'][path] = {k:value(obj,k) for k in ('scalar_parameters','vector_parameters')}
    level = root + 'Levels/Map_Main'
    record_hash(level)
    assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(level)
    actor_api = u.get_editor_subsystem(u.EditorActorSubsystem)
    for actor in actor_api.get_all_level_actors():
        item = {'name':actor.get_name(),'class':actor.get_class().get_path_name(),'label':actor.get_actor_label(),
                'transform':str(actor.get_actor_transform()), 'components':[]}
        for comp in actor.get_components_by_class(u.ActorComponent):
            detail = {'name':comp.get_name(),'class':comp.get_class().get_path_name()}
            if isinstance(comp,u.DirectionalLightComponent):
                detail['properties'] = {k:value(comp,k) for k in ('atmosphere_sun_light',
                    'atmosphere_sun_light_index','intensity','cast_shadows','mobility')}
            if isinstance(comp,u.MeshComponent):
                detail['slots'] = []
                for index in range(comp.get_num_materials()):
                    material = comp.get_material(index)
                    detail['slots'].append([index, str(comp.get_material_slot_names()[index]),
                                            material.get_path_name() if material else None])
            if isinstance(comp,u.SkeletalMeshComponent):
                skm = comp.get_editor_property('skeletal_mesh_asset')
                if skm:
                    detail['mesh'] = skm.get_path_name()
                    record_hash(detail['mesh'].split('.')[0])
                    try:
                        detail['morph_targets'] = [m.get_name() for m in skm.get_all_morph_targets()]
                    except Exception:
                        detail['morph_targets'] = None
                for name in ('animation_mode','anim_class','animation_data','leader_pose_component'):
                    detail[name] = value(comp,name)
                detail['bones'] = {}
                for i in range(comp.get_num_bones()):
                    name = comp.get_bone_name(i)
                    parent = comp.get_parent_bone(name)
                    detail['bones'][str(name)] = str(parent)
            item['components'].append(detail)
        report['scene'].append(item)
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['error'] = traceback.format_exc()
(out / 'Assets.json').write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding='utf-8')
if report['status'] != 'complete':
    raise RuntimeError(report['error'])
