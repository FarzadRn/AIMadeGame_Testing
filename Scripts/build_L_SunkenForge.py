# build_L_SunkenForge.py
# One-time generator for /Game/Levels/L_SunkenForge ("The Sunken Forge", level 2), designed by Claude
# (see Docs/GDD.md, Level 2). Hand-placed layout, not random. After it has run once the map belongs
# to the designer: the script refuses to run while the map exists (OVERWRITE_EXISTING to start over).
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Test1.uproject -run=pythonscript -script="<path>/Scripts/build_L_SunkenForge.py"
#
# Heights (meters): lava -6 (shallow, knee deep), sunken forge pits -2, floor 0, statue terraces +2,
# forge dais +4 (the Core), galleries and the north walkway +7. North is +Y.

import json
import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import build_art as art  # noqa: E402  (helpers only; build_art runs nothing when imported)

# ---------------------------------------------------------------- parameters (meters)
OVERWRITE_EXISTING = False
MAP_PATH = "/Game/Levels/L_SunkenForge"
FORGE = "/Game/Art/Meshes/Forge"
M = 100.0

HALF = 60.0                 # hall is 120 x 120
HALL_HEIGHT = 50.0
WALL_THICKNESS = 2.0
FLOOR_THICKNESS = 8.0
CHASM_RADIUS = 37.0
DAIS_RADIUS = 24.0
DAIS_TOP = 4.0
LAVA_BED = -6.0
LAVA_DEPTH = 0.4            # knee deep
BRIDGE_ANGLES = (0, 90, 180, 270)
BRIDGE_WIDTH = 6.0
CLIMB_OUT_ANGLES = (45, 135, 225, 315)
PARAPET_HEIGHT = 0.6        # enemies (45 cm step) can't cross it, the player can jump it
PARAPET_THICKNESS = 0.4
GALLERY_DEPTH = 6.0
GALLERY_TOP = 7.0
DECK_THICKNESS = 0.8
RAILING_HEIGHT = 1.1        # higher than the player's jump: no falling off galleries
GALLERY_STAIR_Y = -25.0
PILLAR_RING_RADIUS = 46.0
PIT_CENTERS_X = (-15.0, 15.0)
PIT_CENTER_Y = -50.0
PIT_SIZE = (16.0, 10.0)
PIT_DEPTH = 2.0

MAT = "/Game/Art/Materials/"
CORE_CLASS = "/Game/Match/BP_Core.BP_Core_C"
SHELF_CLASS = "/Game/Resources/BP_Shelf.BP_Shelf_C"
STONE_CLASS = "/Game/Resources/BP_StoneNode.BP_StoneNode_C"
NO_BUILD = "NoBuild"

assets = unreal.EditorAssetLibrary
if assets.does_asset_exist(MAP_PATH) and not OVERWRITE_EXISTING:
    raise RuntimeError("%s already exists; the map is hand-edited now. Not overwriting." % MAP_PATH)
if assets.does_asset_exist(MAP_PATH):
    assets.delete_asset(MAP_PATH)

mats = {n: unreal.load_asset(MAT + n) for n in (
    "MI_ForgeFloor", "MI_ForgeWall", "MI_ForgeStone", "MI_ForgeDais", "MI_ForgeWood", "MI_ForgeIron",
    "MI_ForgeGold", "MI_Lava", "MI_Brick")}
cube = unreal.load_asset("/Engine/BasicShapes/Cube.Cube")
cylinder = unreal.load_asset("/Engine/BasicShapes/Cylinder.Cylinder")
GS_BOOL = unreal.GeometryScript_MeshBooleans


# ---------------------------------------------------------------- meshes

def subtract(target, tool):
    options = unreal.GeometryScriptMeshBooleanOptions()
    GS_BOOL.apply_mesh_boolean(target, unreal.Transform(), tool, unreal.Transform(), unreal.GeometryScriptBooleanOperation.SUBTRACT, options)


def build_meshes():
    meshes = {}

    # Floor slab (top at 0) with the chasm and the two forge pits cut out.
    floor = art.Builder()
    floor.box(0, 0, 0, -FLOOR_THICKNESS * M, (2 * HALF + 2) * M, (2 * HALF + 2) * M, FLOOR_THICKNESS * M, steps=8)
    chasm = art.Builder()
    chasm.cyl(0, 0, 0, -(FLOOR_THICKNESS + 1) * M, CHASM_RADIUS * M, (FLOOR_THICKNESS + 2) * M, 64)
    subtract(floor.mesh, chasm.mesh)
    for x in PIT_CENTERS_X:
        pit = art.Builder()
        pit.box(0, x * M, PIT_CENTER_Y * M, -PIT_DEPTH * M, PIT_SIZE[0] * M, PIT_SIZE[1] * M, (PIT_DEPTH + 1) * M)
        subtract(floor.mesh, pit.mesh)
    meshes["Floor"] = floor.save("SM_Forge_Floor", [mats["MI_ForgeFloor"]], nav_blocker=False, complex_collision=True, folder=FORGE)

    bed = art.Builder()                                     # lava bed, the floor under the lava
    bed.cyl(0, 0, 0, -FLOOR_THICKNESS * M, CHASM_RADIUS * M + 50, (FLOOR_THICKNESS + LAVA_BED) * M, 64)
    meshes["LavaBed"] = bed.save("SM_Forge_LavaBed", [mats["MI_ForgeStone"]], nav_blocker=False, folder=FORGE)

    lava = art.Builder()                                    # glowing surface, no collision
    lava.cyl(0, 0, 0, (LAVA_BED + LAVA_DEPTH) * M - 2, CHASM_RADIUS * M - 5, 2, 64)
    meshes["Lava"] = lava.save("SM_Forge_LavaSurface", [mats["MI_Lava"]], uv_size=800, collision=False, folder=FORGE)

    dais = art.Builder()
    dais.cyl(0, 0, 0, -FLOOR_THICKNESS * M, DAIS_RADIUS * M, (FLOOR_THICKNESS + DAIS_TOP) * M, 64)
    dais.cyl(1, 0, 0, DAIS_TOP * M - 60, DAIS_RADIUS * M + 30, 40, 64)       # gold trim band just below the rim
    meshes["Dais"] = dais.save("SM_Forge_Dais", [mats["MI_ForgeDais"], mats["MI_ForgeGold"]], nav_blocker=False, folder=FORGE)

    statue = art.Builder()                                  # dwarf king, about 10 m, facing +X
    statue.box(0, 0, 0, 0, 420, 420, 150)                   # pedestal
    statue.box(1, 0, 0, 150, 440, 440, 20)
    for y in (-70, 70):
        statue.box(0, 0, y, 170, 120, 110, 220)             # legs
    statue.box(0, 0, 0, 390, 220, 300, 260)                 # body
    statue.box(1, 0, 0, 470, 230, 310, 40)                  # gold belt
    statue.cone(0, 115, 0, 650, 90, 15, 230, 8, art.R(pitch=180))   # beard, hanging down the chest
    statue.box(0, 0, 0, 650, 170, 170, 170)                 # head
    statue.cyl(1, 0, 0, 800, 100, 60, 12)                   # helmet
    for y in (-1, 1):
        statue.cone(1, 0, y * 90, 840, 30, 3, 130, 8, art.R(roll=-y * 50))   # horns
        statue.box(0, 40, y * 175, 520, 90, 80, 200)        # arms
    statue.cyl(1, 120, 0, 150, 12, 520, 8)                  # hammer shaft (planted in front)
    statue.box(1, 120, 0, 670, 120, 70, 90)                 # hammer head
    meshes["Statue"] = statue.save("SM_Forge_DwarfStatue", [mats["MI_ForgeStone"], mats["MI_ForgeGold"]], folder=FORGE)

    furnace = art.Builder()                                 # back against the wall (+Y), opening at -Y
    furnace.box(0, 0, 100, 0, 600, 100, 500)                # back
    for x in (-260, 260):
        furnace.box(0, x, -50, 0, 80, 300, 500)             # sides
    furnace.box(0, 0, -50, 380, 600, 300, 120)              # lintel
    furnace.box(0, 0, -50, 0, 600, 300, 40)                 # hearth
    furnace.box(1, 0, 10, 40, 440, 160, 300)                # glowing fire inside
    furnace.box(2, 0, -210, 470, 640, 40, 30)               # iron rim
    meshes["Furnace"] = furnace.save("SM_Forge_Furnace", [mats["MI_ForgeStone"], mats["MI_Lava"], mats["MI_ForgeIron"]], folder=FORGE)

    # Gallery stairs: 28 steps of 25 cm over 14 m, rising along +X (mirrored for the west side).
    stairs = art.Builder()
    for i in range(28):
        stairs.box(0, i * 50 + 25, 0, 0, 50, 400, (i + 1) * 25)
    meshes["GalleryStairs"] = stairs.save("SM_Forge_GalleryStairs", [mats["MI_ForgeStone"]], nav_blocker=False, folder=FORGE)

    terrace_stairs = art.Builder()                          # 8 steps of 25 cm rising along +X
    for i in range(8):
        terrace_stairs.box(0, i * 50 + 25, 0, 0, 50, 600, (i + 1) * 25)
    meshes["TerraceStairs"] = terrace_stairs.save("SM_Forge_TerraceStairs", [mats["MI_ForgeStone"]], nav_blocker=False, folder=FORGE)

    pit_stairs = art.Builder()                              # 8 steps down 2 m, along +X, tops from -0.25 to -2
    for i in range(8):
        pit_stairs.box(0, i * 50 + 25, 0, -PIT_DEPTH * M, 50, 400, PIT_DEPTH * M - (i + 1) * 25)
    meshes["PitStairs"] = pit_stairs.save("SM_Forge_PitStairs", [mats["MI_ForgeStone"]], nav_blocker=False, folder=FORGE)

    art.log("FORGE meshes: %s" % [k for k, v in meshes.items() if v])
    return meshes


# ---------------------------------------------------------------- level

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)


def place(mesh, label, folder, x, y, z, yaw=0.0, pitch=0.0, roll=0.0, scale=(1, 1, 1), material=None, no_build=True, collision=True, shadows=True):
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, z * M), unreal.Rotator(roll, pitch, yaw))
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    if material:
        component.set_material(0, material)
    if not collision:
        component.set_collision_profile_name("NoCollision")
    component.set_cast_shadow(shadows)
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    if no_build:
        actor.tags = [NO_BUILD]
    return actor


def box(label, folder, cx, cy, bottom, sx, sy, sz, material, yaw=0.0, **kw):
    """Engine cube sized sx*sy*sz meters with its bottom at `bottom` (meters)."""
    return place(cube, label, folder, cx, cy, bottom + sz / 2.0, yaw=yaw, scale=(sx, sy, sz), material=material, **kw)


def column(label, folder, cx, cy, bottom, radius, height, material, **kw):
    return place(cylinder, label, folder, cx, cy, bottom + height / 2.0, scale=(radius * 2, radius * 2, height), material=material, **kw)


def ring_segments(label, folder, radius, bottom, height, gaps, material, segment=2.0):
    """Low wall along a circle, skipping angular gaps [(center_deg, half_width_m)]."""
    count = int(2 * math.pi * radius / segment)
    for i in range(count):
        angle = 360.0 * (i + 0.5) / count
        blocked = False
        for center, half_width in gaps:
            delta = (angle - center + 180) % 360 - 180
            if abs(math.radians(delta)) * radius < half_width + segment / 2:
                blocked = True
        if blocked:
            continue
        a = math.radians(angle)
        box("%s_%03d" % (label, i), folder, radius * math.cos(a), radius * math.sin(a), bottom,
            PARAPET_THICKNESS, segment + 0.05, height, material, yaw=angle)


def tilted_slab(label, folder, start, end, width, thickness, material, side_offset=0.0, extra_height=0.0, **kw):
    """Box whose top face runs from start (x, y, z) to end (x, y, z), meters."""
    dx, dy, dz = end[0] - start[0], end[1] - start[1], end[2] - start[2]
    run = math.hypot(dx, dy)
    length = math.hypot(run, dz)
    yaw = math.degrees(math.atan2(dy, dx))
    pitch = math.degrees(math.atan2(dz, run))
    nx, ny = -dy / run, dx / run                          # sideways
    mid = ((start[0] + end[0]) / 2 + nx * side_offset, (start[1] + end[1]) / 2 + ny * side_offset, (start[2] + end[2]) / 2)
    # centre sits half a thickness below the top surface, along the slab's up vector
    up_h, up_z = -math.sin(math.radians(pitch)), math.cos(math.radians(pitch))
    off = (thickness - extra_height) / 2.0
    cx = mid[0] - math.cos(math.radians(yaw)) * up_h * off
    cy = mid[1] - math.sin(math.radians(yaw)) * up_h * off
    cz = mid[2] - up_z * off
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx * M, cy * M, cz * M), unreal.Rotator(0, pitch, yaw))
    actor.static_mesh_component.set_static_mesh(cube)
    actor.static_mesh_component.set_material(0, material)
    actor.set_actor_scale3d(unreal.Vector(length, width, thickness + extra_height))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    actor.tags = [NO_BUILD]
    return actor


def spawn_class(path, label, folder, x, y, z, yaw):
    actor = actors.spawn_actor_from_class(unreal.load_class(None, path), unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0, 0, yaw))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    origin, extent = actor.get_actor_bounds(False)
    location = actor.get_actor_location()
    location.z += z * M - (origin.z - extent.z)
    actor.set_actor_location(location, False, False)
    return actor


def build_level(meshes):
    unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
    stone, wall, dais_mat = mats["MI_ForgeStone"], mats["MI_ForgeWall"], mats["MI_ForgeDais"]

    # ---- hall
    place(meshes["Floor"], "Floor", "Hall", 0, 0, 0, no_build=False)
    place(meshes["LavaBed"], "LavaBed", "Chasm", 0, 0, 0)
    place(meshes["Lava"], "LavaSurface", "Chasm", 0, 0, 0, collision=False, shadows=False)
    place(meshes["Dais"], "ForgeDais", "Dais", 0, 0, 0, no_build=False)
    outer = 2 * HALF + 2 * WALL_THICKNESS
    offset = HALF + WALL_THICKNESS / 2
    for label, x, y, sx, sy in (("Wall_North", 0, offset, outer, WALL_THICKNESS), ("Wall_South", 0, -offset, outer, WALL_THICKNESS),
                                ("Wall_East", offset, 0, WALL_THICKNESS, outer), ("Wall_West", -offset, 0, WALL_THICKNESS, outer)):
        box(label, "Hall", x, y, -FLOOR_THICKNESS, sx, sy, HALL_HEIGHT + FLOOR_THICKNESS, wall)
    ceiling = box("Ceiling", "Hall", 0, 0, HALL_HEIGHT, outer, outer, 1, stone, shadows=False)
    ceiling.static_mesh_component.set_editor_property("affect_distance_field_lighting", False)
    ceiling.static_mesh_component.set_editor_property("affect_dynamic_indirect_lighting", False)
    for i, y in enumerate((-40, -20, 0, 20, 40)):
        box("CeilingBeam_%d" % i, "Hall", 0, y, HALL_HEIGHT - 3, 2 * HALF, 2.0, 3.0, stone)

    # ---- chasm walls: parapets on both edges, open at the bridges and climb-out stairs
    bridge_gap = BRIDGE_WIDTH / 2 + 0.3
    ring_segments("ChasmWall", "Chasm/Parapets", CHASM_RADIUS + PARAPET_THICKNESS / 2, 0, PARAPET_HEIGHT,
                  [(a, bridge_gap) for a in BRIDGE_ANGLES] + [(a, 1.6) for a in CLIMB_OUT_ANGLES], stone)
    ring_segments("DaisWall", "Dais/Parapets", DAIS_RADIUS - PARAPET_THICKNESS / 2, DAIS_TOP, PARAPET_HEIGHT,
                  [(a, bridge_gap) for a in BRIDGE_ANGLES], dais_mat)

    # ---- bridges: sloped decks from the floor up to the dais, with railings and a support pier
    for angle in BRIDGE_ANGLES:
        a = math.radians(angle)
        c, s = math.cos(a), math.sin(a)
        start = ((CHASM_RADIUS + 0.6) * c, (CHASM_RADIUS + 0.6) * s, 0.0)
        end = ((DAIS_RADIUS - 0.6) * c, (DAIS_RADIUS - 0.6) * s, DAIS_TOP)
        tilted_slab("Bridge_%d" % angle, "Bridges", start, end, BRIDGE_WIDTH, 0.8, stone)
        for side in (-1, 1):
            tilted_slab("BridgeRail_%d_%d" % (angle, side), "Bridges", start, end, 0.35, 0.8, stone,
                        side_offset=side * (BRIDGE_WIDTH / 2 + 0.17), extra_height=PARAPET_HEIGHT)
        mid_r = (CHASM_RADIUS + DAIS_RADIUS) / 2
        box("BridgePier_%d" % angle, "Bridges", mid_r * c, mid_r * s, LAVA_BED, 2.5, 2.5, DAIS_TOP / 2 - LAVA_BED - 0.6, stone, yaw=angle)

    # ---- climb-out stairs: along the outer chasm wall from the lava up to the floor
    stair_radius = CHASM_RADIUS - 1.3
    steps = 24
    for angle in CLIMB_OUT_ANGLES:
        for i in range(steps):
            top = (LAVA_BED + PARAPET_HEIGHT) + i * (-(LAVA_BED + PARAPET_HEIGHT)) / (steps - 1)
            step_angle = math.radians(angle) - (steps - 1 - i) * 0.5 / stair_radius   # top step at `angle`
            sx, sy = stair_radius * math.cos(step_angle), stair_radius * math.sin(step_angle)
            yaw = math.degrees(step_angle) + 90
            box("ClimbStep_%d_%02d" % (angle, i), "Chasm/ClimbOut", sx, sy, LAVA_BED, 0.55, 2.4, top - LAVA_BED, stone, yaw=yaw)
            # railing on the lava side, so nobody is pushed off the stairs
            rx, ry = (stair_radius - 1.35) * math.cos(step_angle), (stair_radius - 1.35) * math.sin(step_angle)
            box("ClimbRail_%d_%02d" % (angle, i), "Chasm/ClimbOut", rx, ry, LAVA_BED, 0.55, 0.3, top - LAVA_BED + PARAPET_HEIGHT, stone, yaw=yaw)

    # ---- galleries (+7 m) along east and west walls, north walkway, supports, railings, stairs
    gallery_x = HALF - GALLERY_DEPTH / 2
    for side in (-1, 1):
        box("Gallery_%s" % ("East" if side > 0 else "West"), "Galleries", side * gallery_x, 0, GALLERY_TOP - DECK_THICKNESS,
            GALLERY_DEPTH, 2 * HALF, DECK_THICKNESS, stone)
        for i, y in enumerate(range(-54, 55, 12)):
            column("GalleryPillar_%d_%d" % (side, i), "Galleries", side * (HALF - GALLERY_DEPTH + 0.6), y, 0, 0.7, GALLERY_TOP - DECK_THICKNESS, stone)
            # railing, open where the stairs arrive
            if abs(y - GALLERY_STAIR_Y) > 4:
                box("GalleryRail_%d_%d" % (side, i), "Galleries", side * (HALF - GALLERY_DEPTH + 0.15), y, GALLERY_TOP,
                    0.3, 12.05, RAILING_HEIGHT, stone)
        stairs = place(meshes["GalleryStairs"], "GalleryStairs_%d" % side, "Galleries",
                       side * (HALF - GALLERY_DEPTH - 14), GALLERY_STAIR_Y, 0, yaw=0 if side > 0 else 180)
    box("Walkway_North", "Galleries", 0, HALF - GALLERY_DEPTH / 2, GALLERY_TOP - DECK_THICKNESS,
        2 * (HALF - GALLERY_DEPTH), GALLERY_DEPTH, DECK_THICKNESS, stone)
    for i, x in enumerate(range(-48, 49, 12)):
        column("WalkwayPillar_%d" % i, "Galleries", x, HALF - GALLERY_DEPTH + 0.6, 0, 0.7, GALLERY_TOP - DECK_THICKNESS, stone)
        box("WalkwayRail_%d" % i, "Galleries", x, HALF - GALLERY_DEPTH + 0.15, GALLERY_TOP, 12.05, 0.3, RAILING_HEIGHT, stone)

    # ---- statue terraces (+2 m) in the corners, with stairs toward the hall
    terrace_center = 46.0
    for sx in (-1, 1):
        for sy in (-1, 1):
            cx, cy = sx * terrace_center, sy * terrace_center
            box("Terrace_%d_%d" % (sx, sy), "Statues", cx, cy, 0, 12, 12, 2, stone)
            # stairs on the side facing the middle of the hall (along Y), rising toward the terrace
            place(meshes["TerraceStairs"], "TerraceStairs_%d_%d" % (sx, sy), "Statues", cx, cy - sy * 10, 0, yaw=90 if sy > 0 else -90)
            statue_yaw = math.degrees(math.atan2(-cy, -cx))
            place(meshes["Statue"], "DwarfKing_%d_%d" % (sx, sy), "Statues", cx, cy, 2, yaw=statue_yaw)

    # ---- colonnade: 8 giant pillars around the chasm
    for i in range(8):
        a = math.radians(22.5 + 45 * i)
        x, y = PILLAR_RING_RADIUS * math.cos(a), PILLAR_RING_RADIUS * math.sin(a)
        column("Pillar_%d" % i, "Colonnade", x, y, 0, 2.0, HALL_HEIGHT, stone)
        column("PillarBase_%d" % i, "Colonnade", x, y, 0, 2.7, 1.2, dais_mat)
        column("PillarCap_%d" % i, "Colonnade", x, y, HALL_HEIGHT - 4.2, 2.7, 1.2, dais_mat)

    # ---- furnaces: three on the north wall (under the walkway), two on the south wall
    for i, x in enumerate((-25, 0, 25)):
        place(meshes["Furnace"], "Furnace_North_%d" % i, "Forge", x, HALF - 2.0, 0, yaw=0)
    for i, x in enumerate((-40, 40)):
        place(meshes["Furnace"], "Furnace_South_%d" % i, "Forge", x, -HALF + 2.0, 0, yaw=180)

    # ---- sunken forge pits: stairs down on their north side, an anvil block in each
    for i, x in enumerate(PIT_CENTERS_X):
        place(meshes["PitStairs"], "PitStairs_%d" % i, "Forge", x - 2, PIT_CENTER_Y + PIT_SIZE[1] / 2, 0, yaw=-90)
        box("PitAnvil_%d" % i, "Forge", x + 4, PIT_CENTER_Y - 2, -PIT_DEPTH, 1.6, 0.9, 1.0, mats["MI_ForgeIron"])

    # ---- mine-cart track along the west side (decoration, walk-through) and a cart
    for i, x in enumerate((-46.6, -45.4)):
        box("Rail_%d" % i, "MineTrack", x, 5, 0, 0.12, 50, 0.12, mats["MI_ForgeIron"], collision=False, no_build=False)
    for i, y in enumerate(range(-20, 31, 1)):
        box("Sleeper_%02d" % i, "MineTrack", -46, y, 0, 1.8, 0.22, 0.06, mats["MI_ForgeWood"], collision=False, no_build=False)
    box("MineCart", "MineTrack", -46, 12, 0.1, 1.6, 2.6, 1.3, mats["MI_ForgeIron"])

    # ---- gameplay
    spawn_class(CORE_CLASS, "Core", "Gameplay", 0, 0, DAIS_TOP, 0)
    start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(8 * M, 0, (DAIS_TOP + 1.2) * M), unreal.Rotator(0, 0, 180))
    start.set_folder_path("Gameplay")
    lava = actors.spawn_actor_from_class(unreal.LavaPool, unreal.Vector(0, 0, LAVA_BED * M), unreal.Rotator(0, 0, 0))
    lava.set_editor_property("inner_radius", DAIS_RADIUS * M)
    lava.set_editor_property("outer_radius", CHASM_RADIUS * M)
    lava.set_editor_property("surface_height", LAVA_DEPTH * M)
    lava.set_actor_label("LavaPool")
    lava.set_folder_path("Gameplay")
    nav = actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 150), unreal.Rotator(0, 0, 0))
    nav.set_folder_path("Gameplay")
    origin, extent = nav.get_actor_bounds(False)
    nav.set_actor_scale3d(unreal.Vector(HALF * M / extent.x, HALF * M / extent.y, 850 / extent.z))

    # ---- breakables: placed with purpose, ~20 of each
    shelves = [(59.2 * s, y, 0, -90 * s) for s in (-1, 1) for y in (-50, -38, -12, 0, 12, 38, 50)]
    shelves += [(-14, 12, DAIS_TOP, 45), (14, -12, DAIS_TOP, 225)]
    shelves += [(-31, -57.5, 0, 0), (31, -57.5, 0, 0), (-12, 57.5, 0, 180), (12, 57.5, 0, 180)]
    stones = [(-35, 50, 0), (35, 50, 0), (-35, -50, 0), (35, -50, 0)]
    stones += [(-37, 57, 0), (37, 57, 0), (-50, 57, 0), (50, 57, 0)]
    stones += [(0, -57, 0), (-52, -57, 0), (52, -57, 0)]
    stones += [(x - 4, PIT_CENTER_Y + 1, -PIT_DEPTH) for x in PIT_CENTERS_X]
    stones += [(-57, 45, GALLERY_TOP), (57, 45, GALLERY_TOP), (-57, -45, GALLERY_TOP), (57, -45, GALLERY_TOP)]
    stones += [(-14, -12, DAIS_TOP), (14, 12, DAIS_TOP), (-50, 22, 0)]
    for i, (x, y, z, yaw) in enumerate(shelves):
        spawn_class(SHELF_CLASS, "Shelf_%02d" % i, "Breakables", x, y, z, yaw)
    for i, (x, y, z) in enumerate(stones):
        spawn_class(STONE_CLASS, "StoneNode_%02d" % i, "Breakables", x, y, z, (i * 47) % 360)

    # ---- temporary lighting (the lighting pass comes later)
    sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 6000), unreal.Rotator(0, -55, 30))
    sun.set_folder_path("Lighting")
    sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 6000), unreal.Rotator(0, 0, 0))
    sky.light_component.set_editor_property("real_time_capture", True)
    sky.set_folder_path("Lighting")
    atmosphere = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
    atmosphere.set_folder_path("Lighting")

    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP_PATH):
        raise RuntimeError("Saving %s failed" % MAP_PATH)
    art.log("FORGE level saved: %d shelves, %d stone nodes" % (len(shelves), len(stones)))


def add_level_row():
    table = unreal.load_asset("/Game/Data/DT_Levels")
    rows = json.loads(unreal.DataTableFunctionLibrary.export_data_table_to_json_string(table))
    rows = [r for r in rows if r["Name"] != "SunkenForge"]
    forge = {"Name": "SunkenForge", "DisplayName": "The Sunken Forge", "Map": MAP_PATH + ".L_SunkenForge",
             "PreviewImage": "None", "WaveToUnlockNext": 2, "EnemyStrengthMultiplier": 1.25,
             "SpawnRateMultiplier": 1.2, "PointsPerWaveCleared": 2, "bHidden": False}
    ruins_index = next((i for i, r in enumerate(rows) if r["Name"] == "Ruins"), 0)
    rows.insert(ruins_index + 1, forge)
    unreal.DataTableFunctionLibrary.fill_data_table_from_json_string(table, json.dumps(rows))
    assets.save_loaded_asset(table)
    art.log("FORGE DT_Levels: %s" % [r["Name"] for r in rows])


meshes = build_meshes()
build_level(meshes)
add_level_row()
