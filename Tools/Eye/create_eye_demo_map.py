"""Build and save the original Eye demonstration level with live runtime bindings."""
import sys

import unreal as u


ROOT = "/Game/NPR/EyeDemo"
MAP = f"{ROOT}/L_NPREye_Demo"
ASSETS = u.get_editor_subsystem(u.EditorAssetSubsystem)
ACTORS = u.get_editor_subsystem(u.EditorActorSubsystem)
LEVELS = u.get_editor_subsystem(u.LevelEditorSubsystem)


def load(name):
    value = ASSETS.load_asset(name)
    if not value:
        raise RuntimeError(f"Missing asset {name}")
    return value


def create_variant(source, shared):
    child, error = u.NPRModulationEditorLibrary.prepare_eye_material(source, 0, shared, f"{ROOT}/Generated")
    if not child:
        raise RuntimeError(error)
    return child


def spawn_mesh(name, object_name, location, scale=20):
    actor = ACTORS.spawn_actor_from_class(u.StaticMeshActor, location)
    actor.set_actor_label(name)
    mesh = actor.get_component_by_class(u.StaticMeshComponent)
    mesh.set_static_mesh(load(f"{ROOT}/Geometry/SM_NPREye{object_name}"))
    mesh.set_world_scale3d(u.Vector(scale, scale, scale))
    return actor, mesh


def put(struct, **values):
    for field, value in values.items():
        struct.set_editor_property(field, value)
    return struct


def bind(actor, mesh, source, derived, mode, physical=False):
    mesh.set_material(0, source)
    parameters = put(
        u.NPREyeParameters(), enabled=True, depth_mode=mode,
        iris_texture=load(f"{ROOT}/T_NPREyeDemoIris"), iris_scale=0.83,
        pupil_mode=u.NPREyePupilMode.ELLIPSE, pupil_radius=0.26,
        depth_map=load(f"{ROOT}/T_NPREyeDemoHeight"),
        highlight_strength=0.0 if physical else 1.0,
        highlight_color=u.LinearColor(1.0, 0.93, 0.82, 1.0),
        emission_strength=0.22,
    )
    fields = (
        "bEnabled", "DepthMode", "IrisTexture", "IrisScale", "PupilMode", "PupilRadius",
        "DepthMap", "HighlightStrength", "HighlightColor", "EmissionStrength",
    )
    override = put(u.NPREyeOverride(), values=parameters, fields=set(fields))
    side = put(u.NPREyeSide(), frame=put(u.NPREyeFrame(), radius=1.0, physical_layers=physical), overrides=override)
    config = put(u.NPREyeSlot(), mesh=mesh, slot=0, primary=side, source=source, derived=derived)
    component, error = u.NPRModulationEditorLibrary.install_eye_binding(config)
    if not component:
        raise RuntimeError(error)
    return component


def create():
    u.AssetRegistryHelpers.get_asset_registry().scan_paths_synchronous([ROOT], True)
    if ASSETS.does_asset_exist(MAP):
        raise RuntimeError(f"Demo level already exists: {MAP}")
    if not LEVELS.new_level(MAP):
        raise RuntimeError(f"Could not create {MAP}")

    source = load("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit")
    derived = create_variant(source, False)
    root_cases = (
        ("Flat plane", "Plane", 0.0, u.NPREyeDepthMode.FLAT),
        ("Parallax plane", "Plane", 49.0, u.NPREyeDepthMode.PARALLAX),
        ("Refracted curve", "Curved", 98.0, u.NPREyeDepthMode.REFRACTED),
        ("Height-map POM", "Curved", 147.0, u.NPREyeDepthMode.PARALLAX_OCCLUSION),
    )
    keep = []
    for label, model, y, mode in root_cases:
        actor, mesh = spawn_mesh(label, model, u.Vector(0, y, 0))
        keep.append(bind(actor, mesh, source, derived, mode))

    actor, inner = spawn_mesh("Geometry inner iris", "Inner", u.Vector(0, 196, 0))
    keep.append(bind(actor, inner, source, derived, u.NPREyeDepthMode.GEOMETRY, physical=True))
    _, surround = spawn_mesh("Geometry sclera aperture", "Aperture", u.Vector(0, 196, 0))
    surround.set_material(0, source)
    _, shell = spawn_mesh("Geometry translucent cornea", "Shell", u.Vector(0, 196, 0))
    shell.set_material(0, load(f"{ROOT}/M_NPREyeCorneaFixture"))

    light = ACTORS.spawn_actor_from_class(u.DirectionalLight, u.Vector(100, 98, 100),
                                        u.Rotator(pitch=-35, yaw=145))
    light.get_component_by_class(u.DirectionalLightComponent).set_intensity(3.0)
    view = u.get_editor_subsystem(u.UnrealEditorSubsystem)
    position = u.Vector(310, 98, 24)
    view.set_level_viewport_camera_info(position, u.MathLibrary.find_look_at_rotation(position, u.Vector(0, 98, 0)))
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Could not save {MAP}")
    u.log(f"Saved {MAP} and {len(keep)} Eye bindings")


def resave():
    if not LEVELS.load_level(MAP):
        raise RuntimeError(f"Could not reopen {MAP}")
    world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
    bindings = [(actor, actor.get_component_by_class(u.NPRStyleBindingComponent))
                for actor in ACTORS.get_all_level_actors()]
    bindings = [(actor, binding) for actor, binding in bindings if binding is not None]
    assert len(bindings) == 5
    source = load("/PrincipledNPR/Surface/M_NPRSurface_DefaultLit")
    derived = load(f"{ROOT}/Generated/MI_Eye")
    for actor, binding in bindings:
        mesh = actor.get_component_by_class(u.StaticMeshComponent)
        binding.restore_materials()
        current = mesh.get_material(0)
        if current != source:
            # The first saved fixture serialized an untracked MID before the save guard was registered.
            if not isinstance(current, u.MaterialInstanceDynamic) or current.get_editor_property("parent") != derived:
                raise RuntimeError(f"Unexpected source in {actor.get_actor_label()}: {current}")
            mesh.set_material(0, source)
        binding.apply_configured_eye()
        current = mesh.get_material(0)
        assert isinstance(current, u.MaterialInstanceDynamic) and current.get_editor_property("parent") == derived
    if not u.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError(f"Could not resave {MAP}")
    u.log(f"Resaved {MAP} with five persisted Eye bindings")


if __name__ == "__main__":
    if "--resave" in sys.argv:
        resave()
    else:
        create()
