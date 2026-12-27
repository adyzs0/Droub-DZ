"""Creates the project materials in /Game/Droub/Materials. Run once in the Unreal editor:
Tools > Execute Python Script, or: UnrealEditor-Cmd.exe Droub.uproject -run=pythonscript -script=Content/Python/droub_setup.py
Safe to run again; existing materials are kept."""
import unreal

ROOT = "/Game/Droub/Materials"
LIB = unreal.MaterialEditingLibrary
P = unreal.MaterialProperty

# name: (metallic, roughness, roughness when wet, noise strength, noise scale in 1/cm, shading)
SPECS = {
    "CarPaint": (0.55, 0.32, 0.20, 0.0, 0.0, "clear"),
    "Glass": (0.0, 0.05, 0.03, 0.0, 0.0, ""),
    "Rubber": (0.0, 0.85, 0.60, 0.15, 0.20, ""),
    "Plastic": (0.0, 0.50, 0.35, 0.0, 0.0, ""),
    "Metal": (0.90, 0.35, 0.22, 0.10, 0.05, ""),
    "Asphalt": (0.0, 0.88, 0.12, 0.45, 0.060, ""),
    "RoadPaint": (0.0, 0.60, 0.18, 0.25, 0.040, ""),
    "Concrete": (0.0, 0.90, 0.45, 0.30, 0.012, ""),
    "Plaster": (0.0, 0.92, 0.70, 0.20, 0.006, ""),
    "Ground": (0.0, 0.97, 0.70, 0.55, 0.004, ""),
    "Rock": (0.0, 0.95, 0.70, 0.45, 0.00006, ""),
    "Bark": (0.0, 0.95, 0.70, 0.40, 0.050, ""),
    "Leaves": (0.0, 0.80, 0.50, 0.60, 0.020, ""),
    "Rain": (0.0, 0.20, 0.20, 0.0, 0.0, "rain"),
    "Emissive": (0.0, 0.40, 0.40, 0.0, 0.0, "emissive"),
}


def node(mat, cls, x, y, **props):
    n = LIB.create_material_expression(mat, cls, x, y)
    for k, v in props.items():
        n.set_editor_property(k, v)
    return n


def scalar(mat, name, value, x, y):
    return node(mat, unreal.MaterialExpressionScalarParameter, x, y, parameter_name=name, default_value=value)


def constant(mat, value, x, y):
    return node(mat, unreal.MaterialExpressionConstant, x, y, r=value)


def build(name, spec):
    metallic, rough, wet_rough, noise, scale, kind = spec
    mat = unreal.AssetToolsHelpers.get_asset_tools().create_asset("M_" + name, ROOT, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    color = node(mat, unreal.MaterialExpressionVectorParameter, -900, 0, parameter_name="Color",
                 default_value=unreal.LinearColor(0.5, 0.5, 0.5, 1))
    wet = scalar(mat, "Wetness", 0.0, -900, 420)
    base = color
    if noise > 0:
        pos = node(mat, unreal.MaterialExpressionWorldPosition, -1300, 180)
        grain = node(mat, unreal.MaterialExpressionNoise, -1100, 180, scale=scale, levels=4,
                     output_min=1.0 - noise, output_max=1.0 + noise)
        LIB.connect_material_expressions(pos, "", grain, "Position")
        base = node(mat, unreal.MaterialExpressionMultiply, -640, 60)
        LIB.connect_material_expressions(color, "", base, "A")
        LIB.connect_material_expressions(grain, "", base, "B")
    # Wet surfaces get darker and smoother.
    dark = node(mat, unreal.MaterialExpressionLinearInterpolate, -480, 300, const_a=1.0, const_b=0.55)
    LIB.connect_material_expressions(wet, "", dark, "Alpha")
    out = node(mat, unreal.MaterialExpressionMultiply, -300, 60)
    LIB.connect_material_expressions(base, "", out, "A")
    LIB.connect_material_expressions(dark, "", out, "B")
    LIB.connect_material_property(out, "", P.MP_BASE_COLOR)
    LIB.connect_material_property(constant(mat, metallic, -300, 220), "", P.MP_METALLIC)
    r = node(mat, unreal.MaterialExpressionLinearInterpolate, -300, 420, const_a=rough, const_b=wet_rough)
    LIB.connect_material_expressions(wet, "", r, "Alpha")
    LIB.connect_material_property(r, "", P.MP_ROUGHNESS)
    if kind == "emissive":
        power = scalar(mat, "Emissive", 0.0, -640, 640)
        glow = node(mat, unreal.MaterialExpressionMultiply, -300, 640)
        LIB.connect_material_expressions(color, "", glow, "A")
        LIB.connect_material_expressions(power, "", glow, "B")
        LIB.connect_material_property(glow, "", P.MP_EMISSIVE_COLOR)
    if kind == "clear":
        mat.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_CLEAR_COAT)
        for prop, value, y in (("MP_CUSTOM_DATA0", 1.0, 760), ("MP_CUSTOM_DATA1", 0.04, 860)):
            target = getattr(P, prop, None) or getattr(P, prop.replace("DATA", "DATA_"), None)
            if target is not None:
                LIB.connect_material_property(constant(mat, value, -300, y), "", target)
            else:
                unreal.log_warning("Droub: set the clear coat inputs of M_CarPaint by hand")
    if kind == "rain":
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        LIB.connect_material_property(constant(mat, 0.22, -300, 760), "", P.MP_OPACITY)
    LIB.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)


made = 0
for material, values in SPECS.items():
    if not unreal.EditorAssetLibrary.does_asset_exist(ROOT + "/M_" + material):
        build(material, values)
        made += 1
unreal.log("Droub: %d materials created, %d already there" % (made, len(SPECS) - made))
