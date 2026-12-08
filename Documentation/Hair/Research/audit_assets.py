"""Read saved UE assets via the project's existing reflection audit. No packages are saved."""
import hashlib
import json
import re
import traceback
from pathlib import Path
import unreal as u

project = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
out = project / 'Saved/HairResearch'
out.mkdir(parents=True, exist_ok=True)
common = '/Game/EndfieldRender/Character/Common/'
chen = '/Game/EndfieldRender/Character/Qianyu/'
asset_lib = u.EditorAssetLibrary
paths = [common + 'Materials/' + name for name in ('M_Common_Hair', 'MI_Hair_Shadow')]
paths += [chen + 'Materials/' + name for name in ('MI_Chen_Hair', 'MI_Chen_Hair_Inst')]
report = {'engine': u.SystemLibrary.get_engine_version(), 'textures': {}, 'curves': {}, 'scene': [],
          'sha256': {}, 'materials': {}}


def value(obj, name):
    try:
        return str(obj.get_editor_property(name))
    except Exception:
        return None


def record_hash(path):
    if path.startswith('/Game/'):
        stem = project / 'Content' / path[6:]
        for ext in ('.uasset', '.umap'):
            file = stem.with_suffix(ext)
            if file.is_file():
                report['sha256'][str(file.relative_to(project)).replace('\\', '/')] = hashlib.sha256(file.read_bytes()).hexdigest()


try:
    dependencies = set()
    for path in paths:
        mat = u.load_asset(path)
        assert mat, path
        raw = u.NPROutlineEditorLibrary.audit_material(mat)
        (out / (mat.get_name() + '.txt')).write_text(raw, encoding='utf-8')
        record_hash(path)
        report['materials'][mat.get_name()] = {k: value(mat, k) for k in
            ('parent', 'blend_mode', 'shading_model', 'material_domain', 'two_sided', 'opacity_mask_clip_value',
             'base_property_overrides')}
        dependencies.update(re.findall(r"(/Game/EndfieldRender/[\w/]+)\.[\w]+", raw))
    carrier = u.new_object(u.Material, name='HairLayerAuditCarrier')
    for name in ('ML_None', 'ML_VertexMask', 'ML_Mask'):
        path = common + 'Materials/MaterialLayers/' + name
        layer = u.load_asset(path)
        assert layer, path
        call = u.MaterialEditingLibrary.create_material_expression(carrier, u.MaterialExpressionMaterialFunctionCall, 0, 0)
        call.set_editor_property('material_function', layer)
        record_hash(path)
    raw = u.NPROutlineEditorLibrary.audit_material(carrier)
    (out / 'Layers.txt').write_text(raw, encoding='utf-8')
    dependencies.update(re.findall(r"(/Game/EndfieldRender/[\w/]+)\.[\w]+", raw))
    dependencies.update(chen + 'Tex/T_actor_chen_hair_01_' + x for x in ('D', 'HN', 'P', 'ST'))
    for path in sorted(dependencies):
        record_hash(path)
        obj = u.load_asset(path)
        if isinstance(obj, u.Texture2D):
            name = obj.get_name()
            details = {k: value(obj, k) for k in ('srgb', 'compression_settings', 'address_x', 'address_y',
                       'filter', 'lod_group', 'mip_gen_settings', 'flip_green_channel')}
            details['size'] = [obj.blueprint_get_size_x(), obj.blueprint_get_size_y()]
            report['textures'][path] = details
        if isinstance(obj, u.CurveLinearColor):
            report['curves'][path] = [str(obj.get_linear_color_value(i / 16)) for i in range(17)]
    level = '/Game/EndfieldRender/Levels/Map_Main'
    record_hash(level)
    assert u.get_editor_subsystem(u.LevelEditorSubsystem).load_level(level)
    for actor in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors():
        meshes = []
        for component in actor.get_components_by_class(u.MeshComponent):
            materials = [component.get_material(i) for i in range(component.get_num_materials())]
            meshes.append({'component': component.get_name(), 'slots': list(map(str, component.get_material_slot_names())),
                           'materials': [m.get_path_name() if m else None for m in materials],
                           'asset': value(component, 'skeletal_mesh_asset')})
        report['scene'].append({'actor': actor.get_name(), 'label': actor.get_actor_label(),
                                'location': str(actor.get_actor_location()), 'rotation': str(actor.get_actor_rotation()),
                                'meshes': meshes})
    report['status'] = 'complete'
except Exception:
    report['status'] = 'failed'
    report['error'] = traceback.format_exc()
(out / 'Assets.json').write_text(json.dumps(report, ensure_ascii=False, indent=2), encoding='utf-8')
if report['status'] != 'complete':
    raise RuntimeError(report['error'])
