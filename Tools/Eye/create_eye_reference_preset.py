"""Save an Eye preset and an optional source-instance layer for the reference character."""
import unreal as u


ASSETS = u.get_editor_subsystem(u.EditorAssetSubsystem)
TOOLS = u.AssetToolsHelpers.get_asset_tools()
DESTINATION = "/Game/NPR/EyeDemo/Reference"
OWNER = "PrincipledNPR.Eye.ReferencePreset.v1"
SOURCE = "/Game/EndfieldRender/Character/Qianyu/Materials/MI_Chen_Eye"
IRIS = "/Game/EndfieldRender/Character/Qianyu/Tex/T_actor_chen_iris_01_D"
HEIGHT = "/Game/EndfieldRender/Character/Common/Tex/T_Eye"


def owned(name, asset_class, factory):
    path = f"{DESTINATION}/{name}"
    if ASSETS.does_asset_exist(path):
        asset = ASSETS.load_asset(path)
        assert ASSETS.get_metadata_tag(asset, "NPREyeOwner") == OWNER, path
        return asset
    asset = TOOLS.create_asset(name, DESTINATION, asset_class, factory)
    assert asset, path
    ASSETS.set_metadata_tag(asset, "NPREyeOwner", OWNER)
    return asset


def main():
    factory = u.DataAssetFactory()
    factory.set_editor_property("data_asset_class", u.NPRStyleProfile)
    profile = owned("SP_NPREyeChen", u.NPRStyleProfile, factory)
    preset = u.NPREyeParameters()
    values = {
        "enabled": True,
        "depth_mode": u.NPREyeDepthMode.PARALLAX_OCCLUSION,
        "iris_depth": 0.035,
        "iris_texture": ASSETS.load_asset(IRIS),
        "iris_brightness": 2.6,
        "iris_scale": 0.93,
        "pupil_mode": u.NPREyePupilMode.BAKED,
        "highlight_strength": 0.0,
        "limbus_width": 0.0,
        "depth_map": ASSETS.load_asset(HEIGHT),
        "depth_map_channel": u.NPREyeMaskChannel.GREEN,
        "pom_min_steps": 25,
        "pom_max_steps": 45,
    }
    assert values["iris_texture"] and values["depth_map"]
    for prop, value in values.items():
        preset.set_editor_property(prop, value)
    profile.set_editor_property("style_id", "EyeChenReference")
    profile.set_editor_property("eye", preset)
    assert ASSETS.save_loaded_asset(profile, False)

    source = ASSETS.load_asset(SOURCE)
    assert source
    baseline = owned("MI_NPREyeChen_Source", u.MaterialInstanceConstant, u.MaterialInstanceConstantFactoryNew())
    edit = u.MaterialEditingLibrary
    edit.set_material_instance_parent(baseline, source)
    edit.set_material_instance_scalar_parameter_value(baseline, "Height Ratio_BaseColor", 0.0)
    assert edit.get_material_instance_scalar_parameter_value(baseline, "Height Ratio_BaseColor") == 0.0
    source_glint = edit.get_material_instance_scalar_parameter_value(source, "Height Ratio_HighLight")
    assert source_glint != 0 and edit.get_material_instance_scalar_parameter_value(baseline, "Height Ratio_HighLight") == source_glint
    assert ASSETS.save_loaded_asset(baseline, False)
    u.log(f"Saved reference preset {profile.get_path_name()} and source {baseline.get_path_name()}")


if __name__ == "__main__":
    main()
