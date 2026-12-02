# build_power.py
# Phase 3 power (see Docs/GDD.md, Phase 3 Power): art, blueprints and data.
# - Art: SM_PowerGenerator, SM_Lamp, SM_PowerRing (flat ring, 100 cm radius), M_PowerRing +
#   MI_FX_PowerRing (faint blue, unlit), MI_FX_PowerSpark (small blue glow on powered buildings).
# - Blueprints: /Game/Buildings/BP_PowerGenerator (APowerGenerator), BP_Lamp (ALamp).
# - Data: DT_Buildings rows PowerGenerator and Lamp; Builder talent nodes Power and the powered
#   buff nodes (modifiers scoped to the building tag plus Building.Powered).
# Re-runnable. Run it again after build_art.py (which does not know these assets).
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Test1.uproject -run=pythonscript -script="<path>/Scripts/build_power.py"

import json
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_art as art  # noqa: E402  (helpers only)

DATA = "/Game/Data"
DTL = unreal.DataTableFunctionLibrary
log = art.log


def mat(name):
    return unreal.load_asset("%s/%s" % (art.MAT, name))


# ---------------------------------------------------------------- art

def build_materials():
    m = art.new_material("M_PowerRing")
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("two_sided", True)
    color = art.expr(m, unreal.MaterialExpressionVectorParameter, -400, 0, parameter_name="Color",
                     default_value=unreal.LinearColor(0.1, 0.25, 0.6, 1))
    art.MEL.connect_material_property(color, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    art.finish(m)
    ring = art.instance("MI_FX_PowerRing", m, vectors={"Color": (0.08, 0.2, 0.5, 1)})
    # A dim copy of the Core crystal: the generator glows softly in the dark ruins.
    art.instance("MI_PowerCrystal", mat("M_Surface"), unreal.load_asset(art.TEX + "/T_Crystal"), {"Roughness": 0.2}, {"EmissiveColor": (0.3, 0.6, 0.7, 1)})
    spark = art.instance("MI_FX_PowerSpark", mat("M_GlowSprite"), unreal.load_asset(art.TEX + "/T_GlowDot"),
                         vectors={"Color": (0.3, 0.6, 1.6, 1)})
    return ring, spark


def build_meshes(ring_material):
    stone, iron, crystal, wood = mat("MI_Stone"), mat("MI_Iron"), mat("MI_PowerCrystal"), mat("MI_WoodDark")
    meshes = {}

    b = art.Builder()                                   # generator, 2 x 2: stone base, iron drum, crystal on top
    b.box(0, 0, 0, 0, 190, 190, 20)
    b.cyl(1, 0, 0, 20, 55, 100, 16)
    for x, y in ((60, 60), (-60, 60), (60, -60), (-60, -60)):
        b.cyl(1, x, y, 20, 10, 70, 8)                   # four coil posts
    b.cone(2, 0, 0, 120, 30, 0, 70, 6)                  # crystal
    meshes["PowerGenerator"] = b.save("SM_PowerGenerator", [stone, iron, crystal])

    b = art.Builder()                                   # lamp, 1 x 1: small base, post, cage
    b.box(0, 0, 0, 0, 60, 60, 12)
    b.cyl(0, 0, 0, 12, 6, 160, 8)
    b.box(1, 0, 0, 172, 30, 30, 34)
    b.box(0, 0, 0, 206, 38, 38, 6)
    meshes["Lamp"] = b.save("SM_Lamp", [iron, wood])

    b = art.Builder()                                   # ring: 64 thin flat pieces around a 100 cm radius
    pieces = 64
    length = 2 * math.pi * 100 / pieces + 0.6
    for i in range(pieces):
        angle = 360.0 * i / pieces
        rad = math.radians(angle)
        b.box(0, 100 * math.cos(rad), 100 * math.sin(rad), 0, 3, length, 1, art.R(yaw=angle))
    meshes["PowerRing"] = b.save("SM_PowerRing", [ring_material], collision=False, nav_blocker=False)
    return meshes


def blueprint(name, parent_class, mesh):
    path = "/Game/Buildings/" + name
    bp = unreal.load_asset(path) if art.assets.does_asset_exist(path) else None
    if not bp:
        factory = unreal.BlueprintFactory()
        factory.set_editor_property("parent_class", parent_class)
        bp = art.tools.create_asset(name, "/Game/Buildings", unreal.Blueprint, factory)
    art.set_mesh(art.components(bp)["Mesh"], mesh)
    art.save_bp(bp)
    return "/Script/Engine.BlueprintGeneratedClass'%s.%s_C'" % (path, name)


# ---------------------------------------------------------------- data

def rows_of(table):
    return json.loads(table.export_to_json_string())


def fill(table, rows):
    ok = DTL.fill_data_table_from_json_string(table, json.dumps(rows))
    art.assets.save_loaded_asset(table)
    log("POWER %s: %s, %d rows" % (table.get_name(), ok, len(rows)))


def upsert(rows, row):
    for i, existing in enumerate(rows):
        if existing["Name"] == row["Name"]:
            rows[i] = row
            return
    rows.append(row)


def tag(name):
    return {"TagName": name}


def cost(**amounts):
    return [{"ResourceTag": tag("Resource." + k), "Amount": v} for k, v in amounts.items()]


def powered(stat, kind, value, building):
    """Talent effect: a stat modifier that only counts for that building type while powered."""
    return {"EffectType": "StatModifier", "UnlockTag": tag("None"),
            "StatModifier": {"StatTag": tag(stat), "ModifierType": kind, "Value": value,
                             "ScopeTag": tag(building), "ExtraScopeTag": tag("Building.Powered")}}


def unlock(name):
    return {"EffectType": "Unlock", "UnlockTag": tag(name),
            "StatModifier": {"StatTag": tag("None"), "ModifierType": "Flat", "Value": 0, "ScopeTag": tag("None"), "ExtraScopeTag": tag("None")}}


def node(name, title, parent, cost_points, x, y, description, effects, ranks=1):
    return {"Name": name, "DisplayName": title, "Branch": "Builder", "Cost": cost_points, "MaxRanks": ranks,
            "Parents": [parent], "Description": description, "Effects": effects,
            "UIPosition": {"X": x, "Y": y}, "bComingSoon": False}


def build_data(generator_class, lamp_class):
    buildings = unreal.load_asset(DATA + "/DT_Buildings")
    rows = rows_of(buildings)
    upsert(rows, {"Name": "PowerGenerator", "BuildingTag": tag("Building.PowerGenerator"), "DisplayName": "Power generator",
                  "Description": "Powers everything in its ring: powered buildings get stronger.",
                  "BuildingClass": generator_class, "Footprint": {"X": 2, "Y": 2}, "Costs": cost(Stone=15, Iron=10),
                  "MaxHealth": 300, "Armor": 0, "IconOverride": "None", "bNeedsPower": False})
    upsert(rows, {"Name": "Lamp", "BuildingTag": tag("Building.Lamp"), "DisplayName": "Lamp",
                  "Description": "Lights the area. Needs power: place it inside a generator's ring.",
                  "BuildingClass": lamp_class, "Footprint": {"X": 1, "Y": 1}, "Costs": cost(Wood=3, Iron=2),
                  "MaxHealth": 100, "Armor": 0, "IconOverride": "None", "bNeedsPower": True})
    fill(buildings, rows)

    talents = unreal.load_asset(DATA + "/DT_TalentNodes")
    rows = rows_of(talents)
    for row in (
        node("Builder_Power", "Power", "Builder_GunTurret", 2, 2, -1,
             "Build power generators and lamps. Powered buildings get stronger.",
             [unlock("Building.PowerGenerator"), unlock("Building.Lamp")]),
        node("Power_GunTurret", "Powered turret", "Builder_Power", 1, 2, -2,
             "Powered gun turrets: +25% fire rate, shots arc lightning to 1 enemy.",
             [powered("Stat.AttackSpeed", "Percent", 0.25, "Building.GunTurret"),
              powered("Stat.ChainJumps", "Flat", 1, "Building.GunTurret")]),
        node("Power_TurretArc", "Forked arc", "Power_GunTurret", 1, 2, -3,
             "Powered gun turret lightning arcs to 1 more enemy.",
             [powered("Stat.ChainJumps", "Flat", 1, "Building.GunTurret")]),
        node("Power_FlameTower", "Powered flame tower", "Builder_Power", 1, 1, -3,
             "Powered flame towers: +30% range.",
             [powered("Stat.AttackRange", "Percent", 0.3, "Building.FlameTower")]),
        node("Power_Wall", "Shock walls", "Builder_Power", 1, 3, -1,
             "Powered walls shock enemies next to them: 4 damage/s.",
             [powered("Stat.AuraDamage", "Flat", 4, "Building.Wall")]),
        node("Power_SpikeTrap", "Stun traps", "Builder_Power", 1, 3, -2,
             "Powered spike traps stun enemies for 0.75 s.",
             [powered("Stat.StunSeconds", "Flat", 0.75, "Building.SpikeTrap")]),
        node("Power_Generators", "Powered generators", "Builder_Power", 1, 4, -2,
             "Powered stone and wood generators: +15% production.",
             [powered("Stat.ProductionRate", "Percent", 0.15, "Building.StoneGenerator"),
              powered("Stat.ProductionRate", "Percent", 0.15, "Building.WoodGenerator")]),
    ):
        upsert(rows, row)
    fill(talents, rows)


def main():
    ring_material, _ = build_materials()
    meshes = build_meshes(ring_material)
    generator_class = blueprint("BP_PowerGenerator", unreal.PowerGenerator, meshes["PowerGenerator"])
    lamp_class = blueprint("BP_Lamp", unreal.Lamp, meshes["Lamp"])
    build_data(generator_class, lamp_class)
    log("POWER done")


if __name__ == "__main__":
    main()
