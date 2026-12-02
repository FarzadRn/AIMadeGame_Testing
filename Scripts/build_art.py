# build_art.py
# Grey-box art pass: generates textures (art_textures.py), materials and simple meshes (Geometry
# Script), then puts them on the Blueprints, DT_Guns and the L_Ruins level pieces.
# Re-runnable: everything under /Game/Art is rebuilt. Run with the editor closed:
#   UnrealEditor-Cmd.exe Test1.uproject -run=pythonscript -script="<path>/Scripts/build_art.py"
#
# Conventions: buildings, breakables and pickups have their pivot at the bottom center (as before).
# L_Ruins pieces are 1 m unit meshes centered on the pivot (actors scale them). Turret heads have
# their pivot at the yaw center; barrels point along +X. Flash/flame cone: apex at the origin,
# 100 cm along +X, 50 cm end radius. Projectiles point along +X.

import json
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import art_sounds  # noqa: E402
import art_textures  # noqa: E402

PROJECT = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
PNG_DIR = os.path.join(PROJECT, "Saved", "art", "png")
ART = "/Game/Art"
TEX, MAT, MESH = ART + "/Textures", ART + "/Materials", ART + "/Meshes"

assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
log = unreal.log_warning   # warnings show in the commandlet output


def fresh(path):
    if assets.does_asset_exist(path):
        assets.delete_asset(path)


# ================================================================ textures

def build_textures():
    os.makedirs(PNG_DIR, exist_ok=True)
    tasks = []
    for name, maker in art_textures.ALL.items():
        file_path = os.path.join(PNG_DIR, name + ".png")
        maker(file_path)
        task = unreal.AssetImportTask()
        task.filename = file_path
        task.destination_path = TEX
        task.destination_name = name
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    textures = {name: unreal.load_asset("%s/%s" % (TEX, name)) for name in art_textures.ALL}
    for name, texture in textures.items():
        if name.startswith("T_Enemy"):
            texture.set_editor_property("filter", unreal.TextureFilter.TF_BILINEAR)
            texture.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
            texture.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
            assets.save_loaded_asset(texture)
    log("ART textures: %d" % len(textures))
    return textures


# ================================================================ materials

def new_material(name):
    path = "%s/%s" % (MAT, name)
    fresh(path)
    return tools.create_asset(name, MAT, unreal.Material, unreal.MaterialFactoryNew())


def expr(material, cls, x, y, **props):
    e = MEL.create_material_expression(material, cls, x, y)
    for key, value in props.items():
        e.set_editor_property(key, value)
    return e


def link(a, a_out, b, b_in):
    if not MEL.connect_material_expressions(a, a_out, b, b_in):
        log("ART link failed: %s.%s -> %s.%s" % (a.get_class().get_name(), a_out, b.get_class().get_name(), b_in))


def finish(material):
    MEL.recompile_material(material)
    assets.save_loaded_asset(material)


def pbr_outputs(material, base, x=-300):
    rough = expr(material, unreal.MaterialExpressionScalarParameter, x, 200, parameter_name="Roughness", default_value=0.85)
    metal = expr(material, unreal.MaterialExpressionScalarParameter, x, 300, parameter_name="Metallic", default_value=0.0)
    MEL.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.connect_material_property(metal, "", unreal.MaterialProperty.MP_METALLIC)


def build_world_aligned(default_texture):
    """Triplanar: three planar samples by world position, blended by the world normal."""
    m = new_material("M_WorldAligned")
    tex = expr(m, unreal.MaterialExpressionTextureObjectParameter, -1600, 0, parameter_name="Texture", texture=default_texture)
    pos = expr(m, unreal.MaterialExpressionWorldPosition, -1600, 300)
    tile = expr(m, unreal.MaterialExpressionScalarParameter, -1600, 400, parameter_name="TileSize", default_value=400.0)
    uvw = expr(m, unreal.MaterialExpressionDivide, -1400, 300)
    link(pos, "", uvw, "A")
    link(tile, "", uvw, "B")
    samples = []
    for i, (r, g, b) in enumerate(((True, True, False), (True, False, True), (False, True, True))):
        mask = expr(m, unreal.MaterialExpressionComponentMask, -1200, 200 + i * 150, r=r, g=g, b=b, a=False)
        link(uvw, "", mask, "")
        sample = expr(m, unreal.MaterialExpressionTextureSample, -1000, i * 250)
        link(mask, "", sample, "UVs")
        link(tex, "", sample, "Tex")
        samples.append(sample)
    normal = expr(m, unreal.MaterialExpressionVertexNormalWS, -1200, 700)
    sq = expr(m, unreal.MaterialExpressionMultiply, -1050, 700)
    link(normal, "", sq, "A")
    link(normal, "", sq, "B")
    sq2 = expr(m, unreal.MaterialExpressionMultiply, -950, 700)
    link(sq, "", sq2, "A")
    link(sq, "", sq2, "B")
    ones = expr(m, unreal.MaterialExpressionConstant3Vector, -950, 850, constant=unreal.LinearColor(1, 1, 1, 1))
    total = expr(m, unreal.MaterialExpressionDotProduct, -850, 800)
    link(sq2, "", total, "A")
    link(ones, "", total, "B")
    weights = expr(m, unreal.MaterialExpressionDivide, -750, 700)
    link(sq2, "", weights, "A")
    link(total, "", weights, "B")
    # sample 0 uses XY (top, weight Z), 1 uses XZ (weight Y), 2 uses YZ (weight X)
    blend = None
    for i, channel in enumerate(((False, False, True), (False, True, False), (True, False, False))):
        w = expr(m, unreal.MaterialExpressionComponentMask, -650, 600 + i * 120, r=channel[0], g=channel[1], b=channel[2], a=False)
        link(weights, "", w, "")
        part = expr(m, unreal.MaterialExpressionMultiply, -500, i * 250)
        link(samples[i], "RGB", part, "A")
        link(w, "", part, "B")
        if blend is None:
            blend = part
        else:
            add = expr(m, unreal.MaterialExpressionAdd, -400, i * 250)
            link(blend, "", add, "A")
            link(part, "", add, "B")
            blend = add
    tint = expr(m, unreal.MaterialExpressionVectorParameter, -400, -200, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    base = expr(m, unreal.MaterialExpressionMultiply, -250, 0)
    link(blend, "", base, "A")
    link(tint, "", base, "B")
    pbr_outputs(m, base)
    finish(m)
    return m


def build_surface(default_texture):
    """UV-mapped surface for props: texture x tint, optional emissive glow."""
    m = new_material("M_Surface")
    uv = expr(m, unreal.MaterialExpressionTextureCoordinate, -900, 0)
    uv_scale = expr(m, unreal.MaterialExpressionScalarParameter, -900, 100, parameter_name="UVScale", default_value=1.0)
    uvs = expr(m, unreal.MaterialExpressionMultiply, -750, 0)
    link(uv, "", uvs, "A")
    link(uv_scale, "", uvs, "B")
    sample = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0, parameter_name="Texture", texture=default_texture)
    link(uvs, "", sample, "UVs")
    tint = expr(m, unreal.MaterialExpressionVectorParameter, -600, -200, parameter_name="Tint", default_value=unreal.LinearColor(1, 1, 1, 1))
    base = expr(m, unreal.MaterialExpressionMultiply, -350, 0)
    link(sample, "RGB", base, "A")
    link(tint, "", base, "B")
    glow = expr(m, unreal.MaterialExpressionVectorParameter, -600, 400, parameter_name="EmissiveColor", default_value=unreal.LinearColor(0, 0, 0, 1))
    emissive = expr(m, unreal.MaterialExpressionMultiply, -350, 400)
    link(sample, "RGB", emissive, "A")
    link(glow, "", emissive, "B")
    pbr_outputs(m, base)
    MEL.connect_material_property(emissive, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)
    return m


def build_fire(fire_texture):
    """Unlit additive flame: panning noise x color."""
    m = new_material("M_Fire")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_particle_sprites", True)   # also burning flames on enemy sprites
    pan = expr(m, unreal.MaterialExpressionPanner, -800, 0, speed_x=-1.5, speed_y=0.4)
    sample = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0, parameter_name="Texture", texture=fire_texture)
    link(pan, "", sample, "UVs")
    color = expr(m, unreal.MaterialExpressionVectorParameter, -600, 250, parameter_name="Color", default_value=unreal.LinearColor(4, 2, 1, 1))
    out = expr(m, unreal.MaterialExpressionMultiply, -350, 0)
    link(sample, "RGB", out, "A")
    link(color, "", out, "B")
    MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)
    return m


def build_flame(fire_texture, shape_texture):
    """Additive flame sprite: rising fire noise inside a teardrop shape (fixtures, burning enemies)."""
    m = new_material("M_Flame")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_particle_sprites", True)
    shape = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0, parameter_name="Shape", texture=shape_texture)
    pan = expr(m, unreal.MaterialExpressionPanner, -900, 250, speed_x=0.05, speed_y=0.9)
    noise = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 250, parameter_name="Texture", texture=fire_texture)
    link(pan, "", noise, "UVs")
    color = expr(m, unreal.MaterialExpressionVectorParameter, -700, 500, parameter_name="Color", default_value=unreal.LinearColor(5, 2.2, 0.6, 1))
    body = expr(m, unreal.MaterialExpressionMultiply, -450, 100)
    link(shape, "RGB", body, "A")
    link(noise, "RGB", body, "B")
    out = expr(m, unreal.MaterialExpressionMultiply, -250, 200)
    link(body, "", out, "A")
    link(color, "", out, "B")
    MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)
    return m


def build_glow(dot_texture):
    """Additive glow sprite (health orbs): Texture x Color, steady."""
    m = new_material("M_GlowSprite")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_particle_sprites", True)
    sample = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -600, 0, parameter_name="Texture", texture=dot_texture)
    color = expr(m, unreal.MaterialExpressionVectorParameter, -600, 250, parameter_name="Color", default_value=unreal.LinearColor(0.5, 5, 1, 1))
    out = expr(m, unreal.MaterialExpressionMultiply, -300, 100)
    link(sample, "RGB", out, "A")
    link(color, "", out, "B")
    MEL.connect_material_property(out, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    finish(m)
    return m


def build_sprite(default_texture):
    """Lit translucent enemy sprite (masked did not cut out on the billboard sprite path): enemies
    are lit by the scene and can hide in shadows. Glow (0/1, wave enemies) adds a very soft self-glow
    so a stuck wave enemy can still be found in the dark."""
    m = new_material("M_EnemySprite")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    m.set_editor_property("two_sided", True)
    m.set_editor_property("used_with_particle_sprites", True)
    sample = expr(m, unreal.MaterialExpressionTextureSampleParameter2D, -700, 0, parameter_name="Texture", texture=default_texture)
    glow = expr(m, unreal.MaterialExpressionScalarParameter, -700, 250, parameter_name="Glow", default_value=0.0)
    glow_color = expr(m, unreal.MaterialExpressionVectorParameter, -700, 350, parameter_name="GlowColor", default_value=unreal.LinearColor(0.8, 0.1, 0.05, 1))
    MEL.connect_material_property(sample, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(m, unreal.MaterialExpressionConstant, -500, 150, r=0.9)
    MEL.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # soft glow = Glow * (0.3 * sprite colour + 0.15 * GlowColor)
    tinted = expr(m, unreal.MaterialExpressionMultiply, -500, 220)
    link(sample, "RGB", tinted, "A")
    link(expr(m, unreal.MaterialExpressionConstant, -700, 200, r=0.3), "", tinted, "B")
    rim = expr(m, unreal.MaterialExpressionMultiply, -500, 320)
    link(glow_color, "", rim, "A")
    link(expr(m, unreal.MaterialExpressionConstant, -700, 420, r=0.15), "", rim, "B")
    glow_sum = expr(m, unreal.MaterialExpressionAdd, -400, 270)
    link(tinted, "", glow_sum, "A")
    link(rim, "", glow_sum, "B")
    glow_term = expr(m, unreal.MaterialExpressionMultiply, -300, 270)
    link(glow_sum, "", glow_term, "A")
    link(glow, "", glow_term, "B")
    MEL.connect_material_property(glow_term, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Cut out by color, not alpha: sprite backgrounds are pure black and every drawn pixel
    # (outline included) is brighter. Robust even if a texture's alpha gets compressed away.
    weights = expr(m, unreal.MaterialExpressionConstant3Vector, -500, 500, constant=unreal.LinearColor(20, 20, 20, 1))
    mask = expr(m, unreal.MaterialExpressionDotProduct, -350, 450)
    link(sample, "RGB", mask, "A")
    link(weights, "", mask, "B")
    opacity = expr(m, unreal.MaterialExpressionSaturate, -200, 450)
    link(mask, "", opacity, "")
    MEL.connect_material_property(opacity, "", unreal.MaterialProperty.MP_OPACITY)
    finish(m)
    return m


def instance(name, parent, texture=None, scalars=None, vectors=None):
    path = "%s/%s" % (MAT, name)
    fresh(path)
    mi = tools.create_asset(name, MAT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, parent)
    if texture:
        MEL.set_material_instance_texture_parameter_value(mi, "Texture", texture)
    for key, value in (scalars or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, key, value)
    for key, value in (vectors or {}).items():
        MEL.set_material_instance_vector_parameter_value(mi, key, unreal.LinearColor(*value))
    assets.save_loaded_asset(mi)
    return mi


def build_materials(t):
    world = build_world_aligned(t["T_Rock"])
    surface = build_surface(t["T_Rock"])
    fire_mat = build_fire(t["T_Fire"])
    sprite = build_sprite(t["T_Enemy_Melee"])
    flame = build_flame(t["T_Fire"], t["T_FlameShape"])
    glow = build_glow(t["T_GlowDot"])
    mi = {
        # level (world aligned, TileSize = cm per texture repeat)
        "Floor": instance("MI_Floor", world, t["T_StoneTiles"], {"TileSize": 500}),
        "HallWall": instance("MI_HallWall", world, t["T_Brick"], {"TileSize": 400}, {"Tint": (0.8, 0.8, 0.85, 1)}),
        "Rubble": instance("MI_Rubble", world, t["T_Rock"], {"TileSize": 250}),
        "RuinWall": instance("MI_RuinWall", world, t["T_Brick"], {"TileSize": 300}),
        "Pillar": instance("MI_Pillar", world, t["T_CarvedStone"], {"TileSize": 400}),
        "Ledge": instance("MI_Ledge", world, t["T_CarvedStone"], {"TileSize": 300}, {"Tint": (0.9, 0.85, 0.8, 1)}),
        "Ramp": instance("MI_Ramp", world, t["T_Wood"], {"TileSize": 300}),
        # props (UV mapped)
        "Wood": instance("MI_Wood", surface, t["T_Wood"]),
        "WoodDark": instance("MI_WoodDark", surface, t["T_WoodDark"]),
        "Iron": instance("MI_Iron", surface, t["T_Metal"], {"Metallic": 0.8, "Roughness": 0.5}, {"Tint": (0.5, 0.52, 0.56, 1)}),
        "Brass": instance("MI_Brass", surface, t["T_Metal"], {"Metallic": 0.9, "Roughness": 0.35}, {"Tint": (2.2, 1.6, 0.7, 1)}),
        "Rock": instance("MI_Rock", surface, t["T_Rock"]),
        "Stone": instance("MI_Stone", surface, t["T_CarvedStone"]),
        "Brick": instance("MI_Brick", surface, t["T_Brick"]),
        "Crystal": instance("MI_Crystal", surface, t["T_Crystal"], {"Roughness": 0.2}, {"EmissiveColor": (1.5, 3.0, 3.5, 1)}),
        "MagicOrb": instance("MI_MagicOrb", surface, t["T_Crystal"], {"Roughness": 0.2}, {"Tint": (0.6, 0.2, 1.0, 1), "EmissiveColor": (4.0, 1.0, 6.0, 1)}),
        "Fire": instance("MI_Fire", fire_mat, t["T_Fire"], vectors={"Color": (3.0, 1.4, 0.5, 1)}),
        "MuzzleFlash": instance("MI_MuzzleFlash", fire_mat, t["T_Fire"], vectors={"Color": (8.0, 6.0, 2.5, 1)}),
        "Tracer": instance("MI_Tracer", fire_mat, t["T_Fire"], vectors={"Color": (14.0, 11.0, 5.0, 1)}),
        # small effects (AEffectBurst, burning enemies)
        "FxSpark": instance("MI_FX_Spark", fire_mat, t["T_Fire"], vectors={"Color": (10.0, 5.0, 1.5, 1)}),
        "FxHarvest": instance("MI_FX_Harvest", fire_mat, t["T_Fire"], vectors={"Color": (9.0, 9.0, 5.0, 1)}),
        "FxBurn": instance("MI_FX_Burn", flame, t["T_Fire"], vectors={"Color": (6.0, 2.6, 0.7, 1)}),
        "FxHealthOrb": instance("MI_FX_HealthOrb", glow, t["T_GlowDot"], vectors={"Color": (0.9, 9.0, 2.0, 1)}),
        "FxHeal": instance("MI_FX_Heal", fire_mat, t["T_Fire"], vectors={"Color": (1.0, 8.0, 2.0, 1)}),
        "FxSmoke": instance("MI_FX_Smoke", glow, t["T_GlowDot"], vectors={"Color": (0.35, 0.32, 0.28, 1)}),
        "FxDust": instance("MI_FX_Dust", surface, t["T_Rock"], {"Roughness": 1.0}, {"Tint": (0.9, 0.85, 0.78, 1)}),
        # Phase 2 (Mage): mana orbs, spells, debuff markers, staff
        "FxManaOrb": instance("MI_FX_ManaOrb", glow, t["T_GlowDot"], vectors={"Color": (0.8, 3.0, 10.0, 1)}),
        "FxMana": instance("MI_FX_Mana", fire_mat, t["T_NeutralNoise"], vectors={"Color": (0.8, 2.6, 9.0, 1)}),
        "FxElectric": instance("MI_FX_Electric", flame, t["T_NeutralNoise"], vectors={"Color": (3.0, 5.0, 12.0, 1)}),
        "FxLightning": instance("MI_FX_Lightning", fire_mat, t["T_NeutralNoise"], vectors={"Color": (1.0, 1.4, 3.2, 1)}),   # dark ruins: 1/5
        "FxFireball": instance("MI_FX_Fireball", glow, t["T_GlowDot"], vectors={"Color": (2.4, 0.9, 0.2, 1)}),   # dark ruins: 1/5
        "FxStaffGlow": instance("MI_FX_StaffGlow", glow, t["T_GlowDot"], vectors={"Color": (4.0, 4.0, 4.0, 1)}),
        "StaffWood": instance("MI_StaffWood", surface, t["T_WoodDark"], {"Roughness": 0.9}, {"Tint": (0.4, 0.3, 0.24, 1)}),
        # Level 2 (The Sunken Forge)
        "Lava": instance("MI_Lava", surface, t["T_Fire"], {"Roughness": 0.6, "UVScale": 1.5}, {"EmissiveColor": (6.0, 2.2, 0.6, 1)}),
        "ForgeFloor": instance("MI_ForgeFloor", world, t["T_StoneTiles"], {"TileSize": 400}, {"Tint": (0.72, 0.68, 0.64, 1)}),
        "ForgeWall": instance("MI_ForgeWall", world, t["T_Brick"], {"TileSize": 350}, {"Tint": (0.62, 0.58, 0.58, 1)}),
        "ForgeStone": instance("MI_ForgeStone", world, t["T_CarvedStone"], {"TileSize": 300}, {"Tint": (0.85, 0.8, 0.74, 1)}),
        "ForgeDais": instance("MI_ForgeDais", world, t["T_CarvedStone"], {"TileSize": 250}, {"Tint": (0.95, 0.88, 0.78, 1)}),
        "ForgeWood": instance("MI_ForgeWood", world, t["T_WoodDark"], {"TileSize": 200}),
        "ForgeIron": instance("MI_ForgeIron", world, t["T_Metal"], {"TileSize": 150, "Metallic": 0.8, "Roughness": 0.45}),
        "ForgeGold": instance("MI_ForgeGold", world, t["T_Metal"], {"TileSize": 150, "Metallic": 0.9, "Roughness": 0.35}, {"Tint": (2.2, 1.6, 0.7, 1)}),
    }
    # The electric marker uses crackling sparks as its shape instead of the flame teardrop.
    MEL.set_material_instance_texture_parameter_value(mi["FxElectric"], "Shape", t["T_Electric"])
    assets.save_loaded_asset(mi["FxElectric"])
    for kind in ("Melee", "Ranged", "Magic", "Boss"):
        mi["Enemy" + kind] = instance("MI_Enemy_" + kind, sprite, t["T_Enemy_" + kind])
    log("ART materials: %d" % len(mi))
    return mi


# ================================================================ meshes

GS = unreal.GeometryScript_Primitives
EMPTY = unreal.GeometryScriptMeshSelection()


def R(pitch=0.0, yaw=0.0, roll=0.0):
    return unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)


def T(x=0.0, y=0.0, z=0.0, rot=None, sx=1.0, sy=1.0, sz=1.0):
    return unreal.Transform(unreal.Vector(x, y, z), rot or R(), unreal.Vector(sx, sy, sz))


def opts(material_id):
    o = unreal.GeometryScriptPrimitiveOptions()
    o.material_id = material_id
    return o


class Builder:
    def __init__(self):
        self.mesh = unreal.DynamicMesh()

    def box(self, mid, x, y, z, dx, dy, dz, rot=None, steps=0):
        """Box with its base center at (x, y, z)."""
        GS.append_box(self.mesh, opts(mid), T(x, y, z, rot), dx, dy, dz, steps, steps, steps, unreal.GeometryScriptPrimitiveOriginMode.BASE)

    def cyl(self, mid, x, y, z, radius, height, sides=12, rot=None):
        GS.append_cylinder(self.mesh, opts(mid), T(x, y, z, rot), radius, height, sides, 0, True, unreal.GeometryScriptPrimitiveOriginMode.BASE)

    def cone(self, mid, x, y, z, r0, r1, height, sides=12, rot=None):
        GS.append_cone(self.mesh, opts(mid), T(x, y, z, rot), r0, r1, height, sides, 1, True, unreal.GeometryScriptPrimitiveOriginMode.BASE)

    def sphere(self, mid, x, y, z, radius, sx=1.0, sy=1.0, sz=1.0, steps=6):
        GS.append_sphere_box(self.mesh, opts(mid), T(x, y, z, None, sx, sy, sz), radius, steps, steps, steps, unreal.GeometryScriptPrimitiveOriginMode.CENTER)

    def noise(self, magnitude, frequency, seed):
        layer = unreal.GeometryScriptPerlinNoiseLayerOptions()
        layer.magnitude = magnitude
        layer.frequency = frequency
        layer.random_seed = seed
        o = unreal.GeometryScriptPerlinNoiseOptions()
        o.base_layer = layer
        o.apply_along_normal = True
        o.empty_behavior = unreal.GeometryScriptEmptySelectionBehavior.FULL_MESH_SELECTION
        unreal.GeometryScript_MeshDeformers.apply_perlin_noise_to_mesh2(self.mesh, EMPTY, o)

    def save(self, name, materials, uv_size=100.0, collision=True, nav_blocker=True, complex_collision=False, folder=None):
        """collision: simple shapes from the mesh. nav_blocker: cut out of the navmesh (props, ruins);
        False for walkable pieces. complex_collision: use the triangles (floors with holes)."""
        split = unreal.GeometryScriptSplitNormalsOptions()
        split.split_by_opening_angle = True
        split.opening_angle_deg = 35.0
        unreal.GeometryScript_Normals.compute_split_normals(self.mesh, split, unreal.GeometryScriptCalculateNormalsOptions())
        unreal.GeometryScript_UVs.set_mesh_u_vs_from_box_projection(self.mesh, 0, T(sx=uv_size, sy=uv_size, sz=uv_size), EMPTY)
        path = "%s/%s" % (folder or MESH, name)
        fresh(path)
        o = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
        o.enable_recompute_normals = False
        o.enable_recompute_tangents = True
        o.enable_nanite = False
        o.enable_collision = False
        static_mesh, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(self.mesh, path, o)
        if not static_mesh:
            log("ART mesh failed: %s" % name)
            return None
        slots = []
        for i, mat in enumerate(materials):
            slot = unreal.StaticMaterial()
            slot.set_editor_property("material_interface", mat)
            slot.set_editor_property("material_slot_name", "Slot%d" % i)
            slots.append(slot)
        static_mesh.set_editor_property("static_materials", slots)
        if collision:
            # One convex hull around the whole mesh (add_simple_collisions silently does nothing in
            # commandlets). Blocks movement, interaction traces and shapes the navmesh.
            hull = unreal.GeometryScriptCollisionFromMeshOptions()
            hull.method = unreal.GeometryScriptCollisionGenerationMethod.CONVEX_HULLS
            for key, value in (("simplify_hulls", True), ("convex_hull_target_face_count", 24)):
                try:
                    hull.set_editor_property(key, value)
                except Exception:
                    log("ART collision option missing: %s" % key)
            unreal.GeometryScript_Collision.set_static_mesh_collision_from_mesh(self.mesh, static_mesh, hull)
            if complex_collision:
                static_mesh.get_editor_property("body_setup").set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
            # No walkable navmesh on top: as a dynamic obstacle with the Null area the whole
            # collision shape is cut out of the navmesh, so
            # enemies never spawn or stand on props and ruins (ledges are separate cubes, still walkable).
            # (Python cannot set the area class, and the engine default for obstacles is the
            # walkable "Obstacle" area, so a small C++ helper sets the Null area.)
            nav = static_mesh.get_editor_property("nav_collision") if nav_blocker else None
            if nav_blocker and nav:
                nav.set_editor_property("is_dynamic_obstacle", True)
            if nav_blocker and not unreal.Test1EditorScriptLibrary.make_mesh_navmesh_blocker(static_mesh):
                log("ART no nav collision object on %s" % name)
        assets.save_loaded_asset(static_mesh)
        return static_mesh


ALONG_X = R(pitch=-90.0)          # turns a +Z primitive to point along +X
ALONG_Y = R(pitch=-90.0, yaw=90.0)


def materials_lava(mi):
    return mi["Lava"]


def build_meshes(mi):
    m = {}

    # ---- level pieces (1 m units, centered)
    b = Builder()
    b.box(0, 0, 0, -50, 100, 100, 100, steps=4)
    b.noise(9.0, 0.025, 3)
    m["Rubble"] = b.save("SM_RuinRubble", [mi["Rubble"]])

    b = Builder()
    b.box(0, 0, 0, -50, 100, 100, 70)                      # wall body up to z = 20
    for i, height in enumerate((22, 8, 30, 15)):          # broken, stepped top
        b.box(0, -37.5 + i * 25, 0, 20, 25, 100, height)
    m["RuinWall"] = b.save("SM_RuinWall", [mi["RuinWall"]])

    b = Builder()                                           # intact pillar, real size (3 m x 40 m)
    b.cyl(0, 0, 0, 0, 190, 60, 8)
    b.cyl(0, 0, 0, 60, 170, 40, 8)
    b.cyl(0, 0, 0, 100, 150, 3800, 8)
    b.cyl(0, 0, 0, 3900, 175, 100, 8)
    m["Pillar"] = b.save("SM_Pillar", [mi["Pillar"]])

    b = Builder()                                           # broken pillar, 10 m (actors scale Z)
    b.cyl(0, 0, 0, 0, 190, 60, 8)
    b.cyl(0, 0, 0, 60, 170, 40, 8)
    b.cyl(0, 0, 0, 100, 150, 780, 8)
    b.box(0, -60, -40, 880, 120, 160, 120, R(yaw=20, roll=6))
    b.box(0, 70, 50, 880, 110, 120, 60, R(yaw=-15, pitch=8))
    m["PillarBroken"] = b.save("SM_PillarBroken", [mi["Pillar"]])

    # ---- breakables and pickups (bottom pivot, sizes as the old meshes)
    b = Builder()                                           # shelf 300 x 60 x 300
    for x in (-140, 140):
        b.box(0, x, 0, 0, 20, 60, 300)
    for z in (10, 80, 150, 220, 288):
        b.box(0, 0, 0, z, 260, 56, 8)
    b.box(1, 0, 25, 0, 260, 6, 296)                         # back panel
    for i, (x, z, w, h) in enumerate(((-80, 88, 60, 40), (40, 88, 35, 55), (-30, 158, 80, 35), (90, 228, 45, 45), (-100, 228, 30, 50))):
        b.box(1, x, -5, z, w, 40, h)                        # crates and junk on the boards
    m["Shelf"] = b.save("SM_Shelf", [mi["Wood"], mi["WoodDark"]])

    b = Builder()                                           # stone node, rock cluster 250 x 150 x 300
    b.sphere(0, -15, 0, 150, 110, 1.0, 0.65, 1.35, 8)
    b.sphere(0, 80, 20, 70, 60, 1.0, 0.9, 1.1, 6)
    b.sphere(0, -85, -25, 55, 50, 1.0, 1.0, 1.0, 6)
    b.noise(12.0, 0.02, 7)
    m["StoneNode"] = b.save("SM_StoneNode", [mi["Rock"]])

    b = Builder()
    b.box(0, 0, 0, 0, 36, 200, 10)
    m["Plank"] = b.save("SM_Plank", [mi["Wood"]])

    b = Builder()
    b.sphere(0, 0, 0, 8, 16, 1.0, 0.85, 0.5, 5)
    b.noise(2.0, 0.08, 5)
    m["Pebble"] = b.save("SM_Pebble", [mi["Rock"]])

    # ---- Core: pedestal + crystal, bottom at z = -50 like the old 1 m cube
    b = Builder()
    b.cyl(0, 0, 0, -50, 75, 35, 6)
    b.cyl(0, 0, 0, -15, 60, 20, 6)
    b.cone(1, 0, 0, 5, 2, 48, 70, 6)
    b.cone(1, 0, 0, 75, 48, 2, 140, 6)
    for i, (x, y) in enumerate(((55, 0), (-30, 48), (-30, -48))):
        b.cone(1, x, y, 5, 14, 1, 55, 5, R(pitch=10 if i == 0 else -10, roll=10 * (i - 1)))
    m["Core"] = b.save("SM_Core", [mi["Stone"], mi["Crystal"]])

    # ---- buildings (bottom pivot, inside their footprint)
    b = Builder()                                           # crafting table, 2 x 2
    for x in (-80, 80):
        for y in (-45, 45):
            b.box(0, x, y, 0, 14, 14, 85)
    b.box(0, 0, 0, 85, 190, 115, 12)
    b.box(1, -40, 0, 97, 40, 26, 18)                        # anvil
    b.box(1, -40, 0, 115, 70, 30, 12)
    b.box(1, 55, -30, 97, 30, 30, 25)                       # vise
    b.box(0, 50, 30, 97, 50, 20, 6)                         # plank offcuts
    m["CraftingTable"] = b.save("SM_CraftingTable", [mi["Wood"], mi["Iron"]])

    b = Builder()                                           # defense workshop, 2 x 2
    b.box(0, 0, 0, 0, 195, 195, 20)
    b.box(1, 0, 0, 20, 160, 160, 140)
    b.box(1, 0, -50, 160, 175, 95, 12, R(roll=-25))         # roof halves
    b.box(1, 0, 50, 160, 175, 95, 12, R(roll=25))
    b.cyl(2, -92, 0, 110, 45, 10, 10, ALONG_X)              # big gear on the front
    for i in range(8):
        b.box(2, -94, 0, 110 - 6, 8, 14, 12, R(roll=i * 45.0))
    b.box(2, -82, -60, 20, 6, 30, 80)                       # door frame bits
    m["DefenseWorkshop"] = b.save("SM_DefenseWorkshop", [mi["Stone"], mi["WoodDark"], mi["Iron"]])

    b = Builder()                                           # gun turret base, 1 x 1
    b.cyl(0, 0, 0, 0, 45, 50, 8)
    b.cyl(1, 0, 0, 50, 34, 15, 12)
    m["GunTurretBase"] = b.save("SM_GunTurretBase", [mi["Stone"], mi["Iron"]])

    b = Builder()                                           # gun turret head (yaw pivot), twin barrels
    b.box(0, 0, 0, 0, 50, 42, 30)
    for y in (-10, 10):
        b.cyl(0, 20, y, 15, 5, 55, 10, ALONG_X)
    b.box(1, -20, 0, 30, 20, 30, 8)
    m["GunTurretHead"] = b.save("SM_GunTurretHead", [mi["Iron"], mi["Brass"]], collision=False)

    b = Builder()                                           # flame tower base, 1 x 1
    b.cone(0, 0, 0, 0, 45, 34, 110, 8)
    b.cyl(1, 0, 0, 110, 36, 12, 12)
    m["FlameTowerBase"] = b.save("SM_FlameTowerBase", [mi["Stone"], mi["Iron"]])

    b = Builder()                                           # flame tower head: fuel tank + nozzle
    b.cyl(0, -12, 0, 0, 22, 45, 12)
    b.cone(1, 5, 0, 20, 10, 6, 45, 10, ALONG_X)
    b.cyl(1, -12, 0, 45, 8, 10, 8)
    m["FlameTowerHead"] = b.save("SM_FlameTowerHead", [mi["Iron"], mi["Brass"]], collision=False)

    b = Builder()                                           # spike trap, 1 x 1
    b.box(0, 0, 0, 0, 95, 95, 6)
    for x in (-30, 0, 30):
        for y in (-30, 0, 30):
            b.cone(1, x, y, 6, 6, 0.5, 18, 6)
    m["SpikeTrap"] = b.save("SM_SpikeTrap", [mi["WoodDark"], mi["Iron"]])

    b = Builder()                                           # stone generator, 2 x 2: crusher with hopper
    b.box(0, 0, 0, 0, 195, 195, 20)
    b.box(1, 0, 0, 20, 120, 120, 90)
    b.cone(1, 0, 0, 110, 35, 80, 55, 8)
    b.box(0, 75, 0, 20, 45, 60, 30, R(pitch=-20))           # output chute
    for i, (x, y) in enumerate(((70, -60), (-70, 65), (-75, -60))):
        b.sphere(2, x, y, 40, 22, 1.0, 1.0, 0.8, 4)
    m["StoneGenerator"] = b.save("SM_StoneGenerator", [mi["Stone"], mi["Iron"], mi["Rock"]])

    b = Builder()                                           # wood generator, 2 x 2: saw bench + logs
    b.box(0, 0, 0, 0, 195, 195, 15)
    b.box(0, 0, -30, 15, 150, 60, 60)
    b.cyl(1, -10, -30, 75, 45, 4, 20, ALONG_X)              # saw blade (vertical disc)
    for i, z in enumerate((15, 15, 45)):
        b.cyl(0, -80, 40 + (i - 1) * 28 if i < 2 else 54, z + 15, 15, 160, 10, ALONG_X)
    m["WoodGenerator"] = b.save("SM_WoodGenerator", [mi["WoodDark"], mi["Iron"]])

    b = Builder()                                           # wall, 1 x 2, 3 m, with merlons
    b.box(0, 0, 0, 0, 95, 195, 260)
    for y in (-72, 0, 72):
        b.box(0, 0, y, 260, 95, 48, 40)
    m["Wall"] = b.save("SM_Wall", [mi["Brick"]], uv_size=150)

    # ---- effects, projectiles, gun
    b = Builder()                                           # flash / flame cone
    b.cone(0, 0, 0, 0, 1, 50, 100, 16, ALONG_X)
    m["FlameCone"] = b.save("SM_FlameCone", [mi["Fire"]], collision=False)

    b = Builder()                                           # tracer streak: front tip at the origin, tail along -X
    b.cyl(0, -120, 0, 0, 2.5, 120, 6, ALONG_X)
    m["Tracer"] = b.save("SM_Tracer", [mi["Tracer"]], collision=False)

    b = Builder()                                           # effect particle: 10 cm, centered
    b.box(0, 0, 0, -5, 10, 10, 10)
    m["Particle"] = b.save("SM_Particle", [mi["FxSpark"]], collision=False)

    # ---- light fixtures (ALightFixture); flame offsets are set by Scripts/build_lighting.py
    b = Builder()                                           # wall torch: back plate on the wall, points along +X
    b.box(0, 2, 0, -15, 4, 14, 30)                          # wall plate
    b.box(0, 14, 0, -4, 24, 4, 4)                           # arm
    b.cyl(1, 26, 0, -20, 3, 60, 8)                          # wooden handle
    b.cyl(0, 26, 0, 24, 6, 18, 8)                           # iron cup / wrapped head
    m["WallTorch"] = b.save("SM_WallTorch", [mi["Iron"], mi["WoodDark"]], collision=False)

    b = Builder()                                           # brazier: tripod, bowl, glowing coals (~1 m)
    for i in range(3):
        angle = i * 120.0
        rad = math.radians(angle)
        b.box(0, math.cos(rad) * 18, math.sin(rad) * 18, 0, 6, 6, 80, R(yaw=angle, pitch=-10))
    b.cone(0, 0, 0, 70, 16, 42, 26, 12)                     # bowl, opening upward
    b.cyl(1, 0, 0, 92, 36, 4, 12)                           # coals
    m["Brazier"] = b.save("SM_Brazier", [mi["Iron"], materials_lava(mi)])

    b = Builder()                                           # hanging lantern: pivot at the top (ceiling point)
    b.cyl(0, 0, 0, -80, 1.5, 80, 6)                         # chain
    b.box(0, 0, 0, -84, 26, 26, 4)                          # cage top
    b.box(0, 0, 0, -124, 26, 26, 4)                         # cage bottom
    for x, y in ((-12, -12), (12, -12), (-12, 12), (12, 12)):
        b.box(0, x, y, -122, 3, 3, 38)                      # cage bars
    b.box(1, 0, 0, -118, 14, 14, 26)                        # glowing core
    m["Lantern"] = b.save("SM_Lantern", [mi["Iron"], materials_lava(mi)], collision=False)

    b = Builder()                                           # arrow, along +X, centered
    b.cyl(0, -40, 0, 0, 1.5, 68, 6, ALONG_X)
    b.cone(1, 28, 0, 0, 4, 0.3, 12, 6, ALONG_X)
    for roll in (0, 90):
        b.box(2, -38, 0, -0.5, 14, 0.6, 8, R(roll=roll))
    m["Arrow"] = b.save("SM_Arrow", [mi["Wood"], mi["Iron"], mi["WoodDark"]], collision=False)

    b = Builder()
    b.sphere(0, 0, 0, 0, 14, steps=6)
    m["MagicOrb"] = b.save("SM_MagicOrb", [mi["MagicOrb"]], collision=False)

    b = Builder()                                           # pistol, grip pivot, barrel along +X
    b.box(0, 6, 0, 3, 24, 4, 5)                             # slide
    b.cyl(0, 18, 0, 5.5, 1.2, 2, 8, ALONG_X)                # muzzle
    b.box(1, -2, 0, -9, 5, 3.4, 12, R(pitch=-15))           # grip
    b.box(0, 3, 0, 0, 7, 3, 3)                              # frame
    b.box(0, 4, 0, -3, 6, 1, 3)                             # trigger guard
    m["Pistol"] = b.save("SM_Pistol", [mi["Iron"], mi["WoodDark"]], uv_size=20, collision=False)

    # Phase 1 guns: grip pivot, barrel along +X; muzzle offsets live in DT_Guns (ViewMuzzleOffset)
    b = Builder()                                           # Uzi: compact, magazine through the grip
    b.box(0, 6, 0, 1, 22, 5, 6)                             # receiver
    b.cyl(0, 17, 0, 4, 1.3, 6, 8, ALONG_X)                  # short barrel
    b.box(1, 1, 0, -11, 4, 3.6, 12, R(pitch=-8))            # grip
    b.box(0, 1.5, 0, -18, 3, 3, 8, R(pitch=-8))             # magazine sticking out
    b.box(0, -11, 0, 3, 12, 1.6, 2)                         # wire stock
    m["Uzi"] = b.save("SM_Uzi", [mi["Iron"], mi["WoodDark"]], uv_size=20, collision=False)

    b = Builder()                                           # flamethrower: barrel, nozzle, fuel tank
    b.box(0, 6, 0, 0, 26, 5, 6)                             # body
    b.cyl(0, 19, 0, 3, 2.2, 26, 10, ALONG_X)                # barrel
    b.cone(0, 45, 0, 3, 3.2, 1.6, 5, 10, ALONG_X)           # nozzle
    b.cyl(1, -6, 0, -7, 5.5, 24, 12, ALONG_X)               # brass fuel tank
    b.box(2, -2, 0, -10, 5, 3.4, 11, R(pitch=-15))          # grip
    m["Flamethrower"] = b.save("SM_Flamethrower", [mi["Iron"], mi["Brass"], mi["WoodDark"]], uv_size=20, collision=False)

    b = Builder()                                           # RPG: shoulder tube with a loaded rocket
    b.cyl(0, -30, 0, 6, 6, 75, 14, ALONG_X)                 # tube
    b.cone(1, 45, 0, 6, 5.5, 0.5, 14, 12, ALONG_X)          # warhead in front
    b.box(2, 0, 0, -10, 4, 3, 12, R(pitch=-10))             # grip
    b.box(0, 10, 0, 12, 3, 1.5, 4)                          # sight
    m["RPG"] = b.save("SM_RPG", [mi["Iron"], mi["Brass"], mi["WoodDark"]], uv_size=20, collision=False)

    b = Builder()                                           # rocket projectile, centered, along +X
    b.cyl(0, -25, 0, 0, 6, 40, 12, ALONG_X)
    b.cone(1, 15, 0, 0, 6, 0.5, 14, 12, ALONG_X)
    for roll in (0, 90):
        b.box(0, -21, 0, -6, 10, 1, 12, R(roll=roll))       # fins
    m["Rocket"] = b.save("SM_Rocket", [mi["Iron"], mi["Brass"]], uv_size=20, collision=False)

    # Phase 2 (Mage)
    b = Builder()                                           # lightning bolt segment: 100 cm along +X from the origin
    b.cyl(0, 0, 0, 0, 1.0, 100, 6, ALONG_X)
    m["Beam"] = b.save("SM_Beam", [mi["FxLightning"]], collision=False)

    b = Builder()                                           # staff: shaft along +X; the tip (70, 0, 0) holds a glow sprite
    b.cyl(0, -60, 0, 0, 2.2, 122, 8, ALONG_X)               # shaft
    b.cyl(1, 56, 0, 0, 3.0, 5, 10, ALONG_X)                 # brass collar
    b.cyl(1, -10, 0, 0, 2.6, 7, 10, ALONG_X)                # grip ring
    for roll in (0, 120, 240):                              # three brass prongs cradling the glowing orb
        b.cone(1, 60, 0, 0, 1.4, 0.5, 15, 6, R(pitch=-65.0, roll=roll))
    m["Staff"] = b.save("SM_Staff", [mi["StaffWood"], mi["Brass"]], uv_size=20, collision=False)

    log("ART meshes: %d (%s)" % (len([v for v in m.values() if v]), ", ".join(k for k, v in m.items() if not v) or "all ok"))
    return m


# ================================================================ assignments

subobjects = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)


def components(bp):
    found = {}
    for handle in subobjects.k2_gather_subobject_data_for_blueprint(bp):
        data = unreal.SubobjectDataBlueprintFunctionLibrary.get_data(handle)
        obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(data)
        if obj is not None:
            found[obj.get_name().replace("_GEN_VARIABLE", "")] = obj
    return found


def set_mesh(component, mesh, scale=None, location=None):
    component.set_editor_property("static_mesh", mesh)
    component.set_editor_property("override_materials", [])
    if scale is not None:
        component.set_editor_property("relative_scale3d", unreal.Vector(*scale))
    if location is not None:
        component.set_editor_property("relative_location", unreal.Vector(*location))


def save_bp(bp):
    unreal.BlueprintEditorLibrary.compile_blueprint(bp)
    assets.save_loaded_asset(bp)


def assign_blueprints(m, mi):
    simple = {
        "/Game/Buildings/BP_CraftingTable": m["CraftingTable"],
        "/Game/Buildings/BP_DefenseWorkshop": m["DefenseWorkshop"],
        "/Game/Buildings/BP_SpikeTrap": m["SpikeTrap"],
        "/Game/Buildings/BP_StoneGenerator": m["StoneGenerator"],
        "/Game/Buildings/BP_WoodGenerator": m["WoodGenerator"],
        "/Game/Buildings/BP_Wall": m["Wall"],
        "/Game/Resources/BP_Shelf": m["Shelf"],
        "/Game/Resources/BP_StoneNode": m["StoneNode"],
        "/Game/Resources/BP_Plank": m["Plank"],
        "/Game/Resources/BP_Pebble": m["Pebble"],
        "/Game/Match/BP_Core": m["Core"],
    }
    for path, mesh in simple.items():
        bp = unreal.load_asset(path)
        set_mesh(components(bp)["Mesh"], mesh)
        save_bp(bp)

    # Turrets: base + turning head + flash at the muzzle.
    turrets = {
        "/Game/Buildings/BP_GunTurret": (m["GunTurretBase"], m["GunTurretHead"], (0, 0, 65), (75, 0, 20), (0.25, 0.18, 0.18), mi["MuzzleFlash"], 0.08),
        "/Game/Buildings/BP_FlameTower": (m["FlameTowerBase"], m["FlameTowerHead"], (0, 0, 122), (50, 0, 20), (1, 1, 1), mi["Fire"], 0.35),
    }
    for path, (base, head, head_loc, muzzle, flash_scale, flash_mat, flash_seconds) in turrets.items():
        bp = unreal.load_asset(path)
        parts = components(bp)
        set_mesh(parts["Mesh"], base)
        set_mesh(parts["Head"], head, location=head_loc)
        set_mesh(parts["AttackFlash"], m["FlameCone"], scale=flash_scale, location=muzzle)
        parts["AttackFlash"].set_editor_property("override_materials", [flash_mat])
        unreal.get_default_object(bp.generated_class()).set_editor_property("attack_flash_seconds", flash_seconds)
        save_bp(bp)

    # Enemies: sprites (their Blueprint mesh parts stay for collision, hidden in game by code).
    sprites = {
        "/Game/Enemies/BP_EnemyMelee": mi["EnemyMelee"],
        "/Game/Enemies/BP_EnemyRanged": mi["EnemyRanged"],
        "/Game/Enemies/BP_EnemyMagic": mi["EnemyMagic"],
        "/Game/Enemies/BP_EnemyBoss": mi["EnemyBoss"],
        "/Game/Enemies/BP_EnemyBoss2": mi["EnemyBoss"],
    }
    for path, mat in sprites.items():
        bp = unreal.load_asset(path)
        cdo = unreal.get_default_object(bp.generated_class())
        cdo.set_editor_property("sprite_material", mat)
        cdo.set_editor_property("sprite_width_to_height", 0.75)
        save_bp(bp)

    # Projectiles: point along their flight.
    for path, mesh in (("/Game/Enemies/Projectiles/BP_Arrow", m["Arrow"]), ("/Game/Enemies/Projectiles/BP_MagicOrb", m["MagicOrb"])):
        bp = unreal.load_asset(path)
        parts = components(bp)
        set_mesh(parts["Sphere"], mesh, scale=(1, 1, 1))
        parts["Sphere"].set_collision_profile_name("NoCollision")
        parts["ProjectileMovement"].set_editor_property("rotation_follows_velocity", True)
        save_bp(bp)
    log("ART blueprints assigned")


def assign_gun_table(m):
    table = unreal.load_asset("/Game/Data/DT_Guns")
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    for row in rows:
        if "Pistol" in row["Name"] or "Pistol" in str(row.get("GunTag", "")):
            row["ViewMesh"] = m["Pistol"].get_path_name()
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
    assets.save_loaded_asset(table)
    log("ART DT_Guns: %s" % [(r["Name"], r.get("ViewMesh")) for r in rows])


def bottom_z(actor):
    origin, extent = actor.get_actor_bounds(False)
    return origin.z - extent.z


def put_bottom_at(actor, z):
    location = actor.get_actor_location()
    location.z += z - bottom_z(actor)
    actor.set_actor_location(location, False, False)


def assign_level(m, mi):
    unreal.EditorLoadingAndSavingUtils.load_map("/Game/Levels/L_Ruins")
    counts = {}
    for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        label = actor.get_actor_label()
        component = actor.static_mesh_component
        old_bottom = bottom_z(actor)
        prefix = label.split("_")[0]
        if prefix == "Floor":
            component.set_material(0, mi["Floor"])
        elif prefix in ("Ceiling", "Wall"):
            component.set_material(0, mi["HallWall"])
        elif prefix == "Ledge":
            component.set_material(0, mi["Ledge"])
        elif prefix == "Ramp":
            component.set_material(0, mi["Ramp"])
        elif prefix == "Rubble":
            component.set_static_mesh(m["Rubble"])
        elif prefix == "BrokenWall":
            component.set_static_mesh(m["RuinWall"])
        elif prefix == "Pillar":
            component.set_static_mesh(m["Pillar"])
            actor.set_actor_scale3d(unreal.Vector(1, 1, 1))
        elif prefix == "BrokenPillar":
            # First run: the cube's Z scale is the height in meters; the new mesh is 10 m tall.
            # Later runs: already converted, keep the scale.
            if component.static_mesh is None or component.static_mesh.get_name() != "SM_PillarBroken":
                height_m = actor.get_actor_scale3d().z
                actor.set_actor_scale3d(unreal.Vector(1, 1, height_m / 10.0))
            component.set_static_mesh(m["PillarBroken"])
        else:
            continue
        put_bottom_at(actor, old_bottom)
        counts[prefix] = counts.get(prefix, 0) + 1
    # A navmesh saved by the editor was built from the old meshes and the game would reuse it;
    # without one, the game builds a fresh navmesh at match start (about a second).
    actor_subsystem = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    for actor in actor_subsystem.get_all_level_actors():
        if isinstance(actor, unreal.RecastNavMesh):
            actor_subsystem.destroy_actor(actor)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    unreal.EditorLoadingAndSavingUtils.save_map(world, "/Game/Levels/L_Ruins")
    log("ART L_Ruins pieces: %s" % counts)


def delete_old_meshes():
    removed, kept = [], []
    for folder in ("/Game/Buildings/StaticMeshes", "/Game/Resources/StaticMeshes"):
        for path in assets.list_assets(folder, recursive=True, include_folder=False):
            refs = assets.find_package_referencers_for_asset(path, False)
            if refs:
                kept.append("%s <- %s" % (path, refs))
            else:
                assets.delete_asset(path)
                removed.append(path)
    log("ART old meshes removed: %d, kept (still referenced): %s" % (len(removed), kept))


def build_sounds():
    folder = os.path.join(PROJECT, "Saved", "art", "wav")
    os.makedirs(folder, exist_ok=True)
    tasks = []
    for name, path in art_sounds.build_all(folder).items():
        task = unreal.AssetImportTask()
        task.filename = path
        task.destination_path = ART + "/Audio"
        task.destination_name = "S_" + name
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)
    tools.import_asset_tasks(tasks)
    log("ART sounds: %d" % len([t for t in tasks if assets.does_asset_exist(ART + "/Audio/" + t.destination_name)]))


def main():
    textures = build_textures()
    materials = build_materials(textures)
    meshes = build_meshes(materials)
    build_sounds()
    assign_blueprints(meshes, materials)
    assign_gun_table(meshes)
    assign_level(meshes, materials)
    delete_old_meshes()
    log("ART done")


# Other scripts (build_L_SunkenForge.py) import this file for its helpers without running it.
if __name__ == "__main__":
    main()
