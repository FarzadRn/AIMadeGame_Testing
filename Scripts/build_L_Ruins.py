# build_L_Ruins.py
# One-time grey-box generator for /Game/Levels/L_Ruins ("Dwarven Escape", level 1).
# Spec: Docs/LevelDesign_Ruins.txt. After it has run once, the map belongs to the designer:
# the script refuses to run while L_Ruins exists (set OVERWRITE_EXISTING only to start over).
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Test1.uproject -run=pythonscript -script="<path>/Scripts/build_L_Ruins.py"
#
# How it works: a 1 m grid over the hall tracks what is solid. Ledges are placed first (ramp facing
# the Core, landing kept clear), then PIECE_COUNTS ruin pieces. A piece is only
# kept if (a) every open cell still connects to the Core (nothing sealed off) and (b) every spot a
# 5 m wide walker can stand on still connects to the Core (paths at least 5 m wide). Then shelves
# and stone nodes are spread out with best-candidate sampling.

import math
import random
from collections import deque

import unreal

# ---------------------------------------------------------------- parameters (meters)
SEED = 1201
OVERWRITE_EXISTING = False
MAP_PATH = "/Game/Levels/L_Ruins"

HALL_SIZE = 100.0
HALL_HEIGHT = 40.0          # ceiling height
OUTER_WALL_THICKNESS = 2.0
RING_RADIUS = 20.0          # clear building ring around the Core

# Piece counts (v1 had 35% coverage = 500 rubble, 113 walls, 90 pillars: too crowded).
PIECE_COUNTS = {"rubble": 250, "wall": 38, "pillar": 20}
EDGE_DENSITY = 1.5          # density at the walls vs next to the ring
MIN_PATH_WIDTH = 5.0

PILLAR_WIDTH = 3.0
PILLAR_INTACT_CHANCE = 0.75
PILLAR_BROKEN_HEIGHT = (5.0, 20.0)
WALL_LENGTH = (3.0, 12.0)
WALL_HEIGHT = (1.5, 8.0)
WALL_THICKNESS = 1.0
RUBBLE_SIZE = (1.0, 4.0)
RUBBLE_HEIGHT_FRACTION = (0.35, 0.8)
RUBBLE_TILT_DEGREES = 12.0

LEDGE_COUNT = 12
VANTAGE_LEDGES = 3
LEDGE_HEIGHT = (2.0, 6.0)
LEDGE_TOP_SIZE = (4.0, 10.0)
RAMP_WIDTH = 3.0
RAMP_ANGLE_DEGREES = 25.0
RAMP_THICKNESS = 0.5
LANDING_SIZE = 5            # clear cells in front of each ramp foot
LEDGE_SPACING = 5.0         # free gap kept around ledges and ramps

SHELF_TOTAL = 30
STONE_TOTAL = 30
RING_SHELF_ANGLES = (110.0, 250.0)   # degrees around the Core; the player start is at 0
RING_STONE_ANGLES = (150.0, 210.0)
PROP_CLEARANCE_CELLS = 1    # free cells around a breakable
BEST_CANDIDATE_TRIES = 20

NAV_BOTTOM = -1.0
NAV_TOP = 9.0               # above the highest ledge top plus a player

CORE_CLASS = "/Game/Match/BP_Core.BP_Core_C"
SHELF_CLASS = "/Game/Resources/BP_Shelf.BP_Shelf_C"
STONE_CLASS = "/Game/Resources/BP_StoneNode.BP_StoneNode_C"
CUBE = "/Engine/BasicShapes/Cube.Cube"
CYLINDER = "/Engine/BasicShapes/Cylinder.Cylinder"
NO_BUILD_TAG = "NoBuild"    # BuildComponent refuses to build on actors with this tag

# ---------------------------------------------------------------- grid
CELLS = int(HALL_SIZE)
HALF = HALL_SIZE / 2.0
FREE, RUBBLE, SOLID, LEDGE = 0, 1, 2, 3
rng = random.Random(SEED)


def cell_center(i):
    return i - HALF + 0.5


def cell_of(x):
    return int(math.floor(x + HALF))


def in_ring(i, j):
    return math.hypot(cell_center(i), cell_center(j)) < RING_RADIUS


grid = [[FREE] * CELLS for _ in range(CELLS)]
reserved = [[False] * CELLS for _ in range(CELLS)]
zone_cells = [(i, j) for i in range(CELLS) for j in range(CELLS) if not in_ring(i, j)]
CENTER = (CELLS // 2, CELLS // 2)

# Cells within MIN_PATH_WIDTH/2 of a solid cell can't hold the center of a 5 m walker.
WALKER_RADIUS = MIN_PATH_WIDTH / 2.0
INFLATE_OFFSETS = []
reach = int(math.ceil(WALKER_RADIUS)) + 1
for dx in range(-reach, reach + 1):
    for dy in range(-reach, reach + 1):
        gap = math.hypot(max(abs(dx) - 0.5, 0.0), max(abs(dy) - 0.5, 0.0))
        if gap < WALKER_RADIUS:
            INFLATE_OFFSETS.append((dx, dy))

# blocked_near[i][j] = number of solid cells (or the outer wall) closer than the walker radius
blocked_near = [[0] * CELLS for _ in range(CELLS)]
for i in range(CELLS):
    for j in range(CELLS):
        for dx, dy in INFLATE_OFFSETS:
            ni, nj = i + dx, j + dy
            if not (0 <= ni < CELLS and 0 <= nj < CELLS):
                blocked_near[i][j] += 1


def add_inflation(cells, sign):
    for i, j in cells:
        for dx, dy in INFLATE_OFFSETS:
            ni, nj = i + dx, j + dy
            if 0 <= ni < CELLS and 0 <= nj < CELLS:
                blocked_near[ni][nj] += sign


def flood_all_connected(is_open):
    """True if every open cell is reachable from the center through open cells."""
    total = sum(1 for i in range(CELLS) for j in range(CELLS) if is_open(i, j))
    if not is_open(*CENTER):
        return False
    seen = [[False] * CELLS for _ in range(CELLS)]
    seen[CENTER[0]][CENTER[1]] = True
    queue = deque([CENTER])
    count = 1
    while queue:
        i, j = queue.popleft()
        for ni, nj in ((i + 1, j), (i - 1, j), (i, j + 1), (i, j - 1)):
            if 0 <= ni < CELLS and 0 <= nj < CELLS and not seen[ni][nj] and is_open(ni, nj):
                seen[ni][nj] = True
                count += 1
                queue.append((ni, nj))
    return count == total


def layout_is_connected():
    raw_ok = flood_all_connected(lambda i, j: grid[i][j] == FREE)
    return raw_ok and flood_all_connected(lambda i, j: grid[i][j] == FREE and blocked_near[i][j] == 0)


def rect_cells(cx, cy, length, width, yaw_deg):
    """Grid cells whose centers fall inside a rotated rectangle (length along yaw)."""
    yaw = math.radians(yaw_deg)
    c, s = math.cos(yaw), math.sin(yaw)
    radius = math.hypot(length, width) / 2.0 + 1
    cells = []
    for i in range(cell_of(cx - radius), cell_of(cx + radius) + 1):
        for j in range(cell_of(cy - radius), cell_of(cy + radius) + 1):
            dx, dy = cell_center(i) - cx, cell_center(j) - cy
            along, across = dx * c + dy * s, -dx * s + dy * c
            if abs(along) <= length / 2.0 and abs(across) <= width / 2.0:
                cells.append((i, j))
    if not cells:
        cells.append((cell_of(cx), cell_of(cy)))
    return cells


def disc_cells(cx, cy, diameter):
    r = diameter / 2.0
    cells = [(i, j) for i in range(cell_of(cx - r), cell_of(cx + r) + 1)
             for j in range(cell_of(cy - r), cell_of(cy + r) + 1)
             if math.hypot(cell_center(i) - cx, cell_center(j) - cy) <= r]
    return cells or [(cell_of(cx), cell_of(cy))]


def inside(cells, margin=0):
    return all(margin <= i < CELLS - margin and margin <= j < CELLS - margin for i, j in cells)


# ---------------------------------------------------------------- ledges
ledges = []   # dicts: x, y, w, d, h, ramp (E, dir, length), resource
ledge_solid_cells = []

for index in range(LEDGE_COUNT):
    best = None
    for _ in range(40):
        h = rng.uniform(*LEDGE_HEIGHT)
        w, d = rng.uniform(*LEDGE_TOP_SIZE), rng.uniform(*LEDGE_TOP_SIZE)
        cx, cy = rng.uniform(-HALF + 3, HALF - 3), rng.uniform(-HALF + 3, HALF - 3)
        # Ramp on the side facing the Core, along the dominant axis.
        if abs(cx) >= abs(cy):
            direction = (-math.copysign(1, cx), 0.0)
            edge = (cx + direction[0] * w / 2.0, cy)
        else:
            direction = (0.0, -math.copysign(1, cy))
            edge = (cx, cy + direction[1] * d / 2.0)
        run = h / math.tan(math.radians(RAMP_ANGLE_DEGREES))
        foot = (edge[0] + direction[0] * run, edge[1] + direction[1] * run)
        yaw = math.degrees(math.atan2(direction[1], direction[0]))
        top = rect_cells(cx, cy, w, d, 0)
        ramp = rect_cells((edge[0] + foot[0]) / 2, (edge[1] + foot[1]) / 2, run, RAMP_WIDTH, yaw)
        land_x = foot[0] + direction[0] * (LANDING_SIZE / 2.0 + 0.5)
        land_y = foot[1] + direction[1] * (LANDING_SIZE / 2.0 + 0.5)
        landing = rect_cells(land_x, land_y, LANDING_SIZE, LANDING_SIZE, 0)
        spaced = rect_cells(cx, cy, w + 2 * LEDGE_SPACING, d + 2 * LEDGE_SPACING, 0) + \
            rect_cells((edge[0] + foot[0]) / 2, (edge[1] + foot[1]) / 2, run + 2 * LEDGE_SPACING, RAMP_WIDTH + 2 * LEDGE_SPACING, yaw)
        solid = top + ramp
        if not inside(solid + landing, 1) or any(in_ring(i, j) for i, j in solid + landing):
            continue
        if any(grid[i][j] != FREE or reserved[i][j] for i, j in landing + [c for c in spaced if inside([c])]):
            continue
        # Best candidate: farthest from the ledges already placed (even spread).
        spread = min([math.hypot(cx - l["x"], cy - l["y"]) for l in ledges] or [1e9])
        if best is None or spread > best[0]:
            best = (spread, dict(x=cx, y=cy, w=w, d=d, h=h, edge=edge, dir=direction, run=run, yaw=yaw), solid, landing)
    if best is None:
        unreal.log_warning("L_Ruins: could only place %d ledges" % index)
        break
    _, ledge, solid, landing = best
    for i, j in solid:
        grid[i][j] = LEDGE
    for i, j in landing:
        reserved[i][j] = True
    add_inflation(solid, 1)
    if not layout_is_connected():
        for i, j in solid:
            grid[i][j] = FREE
        for i, j in landing:
            reserved[i][j] = False
        add_inflation(solid, -1)
        continue
    ledges.append(ledge)

for index in rng.sample(range(len(ledges)), max(0, len(ledges) - VANTAGE_LEDGES)):
    ledges[index]["resource"] = True

# ---------------------------------------------------------------- ruin pieces
covered = {kind: 0 for kind in PIECE_COUNTS}
placed_counts = {kind: 0 for kind in PIECE_COUNTS}
pieces = []


def density_weight(x, y):
    d = math.hypot(x, y)
    wall_distance = HALF / max(abs(math.cos(math.atan2(y, x))), abs(math.sin(math.atan2(y, x))))
    t = min(max((d - RING_RADIUS) / max(wall_distance - RING_RADIUS, 1.0), 0.0), 1.0)
    return 1.0 + (EDGE_DENSITY - 1.0) * t


attempts = 0
while attempts < 30000:
    attempts += 1
    budgets = {k: PIECE_COUNTS[k] - placed_counts[k] for k in PIECE_COUNTS}
    if sum(budgets.values()) <= 0:
        break
    roll, kind = rng.uniform(0, sum(budgets.values())), None
    for k, b in budgets.items():
        roll -= b
        if roll <= 0:
            kind = k
            break
    kind = kind or "rubble"

    x, y = rng.uniform(-HALF, HALF), rng.uniform(-HALF, HALF)
    if math.hypot(x, y) < RING_RADIUS or rng.random() > density_weight(x, y) / EDGE_DENSITY:
        continue

    if kind == "rubble":
        size = rng.uniform(*RUBBLE_SIZE)
        piece = dict(kind=kind, x=x, y=y, sx=size, sy=size * rng.uniform(0.7, 1.0),
                     sz=size * rng.uniform(*RUBBLE_HEIGHT_FRACTION), yaw=rng.uniform(0, 180))
        cells = rect_cells(x, y, piece["sx"], piece["sy"], piece["yaw"])
    elif kind == "wall":
        length = rng.uniform(*WALL_LENGTH)
        yaw = rng.choice([0, 90, rng.uniform(0, 180)])
        piece = dict(kind=kind, x=x, y=y, sx=length, sy=WALL_THICKNESS, sz=rng.uniform(*WALL_HEIGHT), yaw=yaw)
        cells = rect_cells(x, y, length, WALL_THICKNESS, yaw)
    else:
        intact = rng.random() < PILLAR_INTACT_CHANCE
        piece = dict(kind=kind, x=x, y=y, sx=PILLAR_WIDTH, sy=PILLAR_WIDTH,
                     sz=HALL_HEIGHT if intact else rng.uniform(*PILLAR_BROKEN_HEIGHT), yaw=0, intact=intact)
        cells = disc_cells(x, y, PILLAR_WIDTH)

    if not inside(cells) or any(in_ring(i, j) or reserved[i][j] for i, j in cells):
        continue
    if any(grid[i][j] not in (FREE, RUBBLE) or (grid[i][j] == RUBBLE and kind != "rubble") for i, j in cells):
        continue
    new_cells = [(i, j) for i, j in cells if grid[i][j] == FREE]
    if not new_cells:
        continue
    for i, j in new_cells:
        grid[i][j] = RUBBLE if kind == "rubble" else SOLID
    add_inflation(new_cells, 1)
    if not layout_is_connected():
        for i, j in new_cells:
            grid[i][j] = FREE
        add_inflation(new_cells, -1)
        continue
    covered[kind] += len(new_cells)
    placed_counts[kind] += 1
    pieces.append(piece)

coverage = sum(covered.values()) / float(len(zone_cells))
unreal.log("L_Ruins layout: %s pieces, coverage %.1f%%, %d ledges, %d attempts" % (
    placed_counts, coverage * 100, len(ledges), attempts))

# ---------------------------------------------------------------- breakables
props = []   # (kind, x, y, z)


def prop_spot_free(i, j):
    c = PROP_CLEARANCE_CELLS
    return all(0 <= i + dx < CELLS and 0 <= j + dy < CELLS and grid[i + dx][j + dy] == FREE and not reserved[i + dx][j + dy]
               for dx in range(-c, c + 1) for dy in range(-c, c + 1))


def mark_prop(i, j):
    c = PROP_CLEARANCE_CELLS
    for dx in range(-c, c + 1):
        for dy in range(-c, c + 1):
            reserved[i + dx][j + dy] = True


counts = {"shelf": 0, "stone": 0}

# Ring: two of each, between the Core area and the ring edge, away from the player start (+X).
for kind, angle in [("shelf", a) for a in RING_SHELF_ANGLES] + [("stone", a) for a in RING_STONE_ANGLES]:
    r = RING_RADIUS * 0.6
    x, y = r * math.cos(math.radians(angle)), r * math.sin(math.radians(angle))
    props.append((kind, x, y, 0.0))
    mark_prop(cell_of(x), cell_of(y))
    counts[kind] += 1

# Resource ledges: 1-2 random breakables on top.
for ledge in ledges:
    if not ledge.get("resource"):
        continue
    amount = rng.randint(1, 2)
    for n in range(amount):
        kind = rng.choice(["shelf", "stone"])
        offset = 0.0 if amount == 1 else (-0.25 if n == 0 else 0.25)
        along_x = abs(ledge["dir"][1]) > 0  # spread along the side without the ramp
        x = ledge["x"] + (offset * ledge["w"] if along_x else -ledge["dir"][0] * ledge["w"] * 0.15)
        y = ledge["y"] + (offset * ledge["d"] if not along_x else -ledge["dir"][1] * ledge["d"] * 0.15)
        props.append((kind, x, y, ledge["h"]))
        counts[kind] += 1

# The rest: spread evenly over the ruins zone floor.
floor_spots = [(i, j) for i, j in zone_cells if prop_spot_free(i, j)]
remaining = [("shelf", SHELF_TOTAL - counts["shelf"]), ("stone", STONE_TOTAL - counts["stone"])]
queue_kinds = []
for kind, amount in remaining:
    queue_kinds += [kind] * max(0, amount)
rng.shuffle(queue_kinds)
placed_xy = [(p[1], p[2]) for p in props]
for kind in queue_kinds:
    best = None
    for _ in range(BEST_CANDIDATE_TRIES):
        i, j = rng.choice(floor_spots)
        if not prop_spot_free(i, j):
            continue
        x, y = cell_center(i), cell_center(j)
        spread = min(math.hypot(x - px, y - py) for px, py in placed_xy)
        if best is None or spread > best[0]:
            best = (spread, i, j)
    if best is None:
        unreal.log_warning("L_Ruins: no room left for a %s" % kind)
        continue
    _, i, j = best
    mark_prop(i, j)
    x, y = cell_center(i), cell_center(j)
    props.append((kind, x, y, 0.0))
    placed_xy.append((x, y))
    counts[kind] += 1

unreal.log("L_Ruins breakables: %d shelves, %d stone nodes" % (counts["shelf"], counts["stone"]))

# ---------------------------------------------------------------- build the map
M = 100.0   # meters -> cm
assets = unreal.EditorAssetLibrary
if assets.does_asset_exist(MAP_PATH) and not OVERWRITE_EXISTING:
    raise RuntimeError("%s already exists; the map is hand-edited now. Not overwriting." % MAP_PATH)
if assets.does_asset_exist(MAP_PATH):
    assets.delete_asset(MAP_PATH)

world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cube_mesh = unreal.load_asset(CUBE)
cylinder_mesh = unreal.load_asset(CYLINDER)


def put_bottom_at(actor, z_cm):
    origin, extent = actor.get_actor_bounds(False)
    location = actor.get_actor_location()
    location.z += z_cm - (origin.z - extent.z)
    actor.set_actor_location(location, False, False)


def shape(mesh, label, folder, x, y, bottom_z, sx, sy, sz, yaw=0.0, pitch=0.0, roll=0.0, no_build=True, shadows=True):
    """Static mesh scaled to sx*sy*sz meters (engine basic shapes are 1 m), bottom at bottom_z meters."""
    actor = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x * M, y * M, 0), unreal.Rotator(roll, pitch, yaw))
    component = actor.static_mesh_component
    component.set_static_mesh(mesh)
    component.set_cast_shadow(shadows)
    actor.set_actor_scale3d(unreal.Vector(sx, sy, sz))
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    if no_build:
        actor.tags = [NO_BUILD_TAG]
    put_bottom_at(actor, bottom_z * M)
    return actor


# Hall: floor (buildable), walls, ceiling (casts no shadow so the sun still lights the hall).
outer = HALL_SIZE + 2 * OUTER_WALL_THICKNESS
shape(cube_mesh, "Floor", "Hall", 0, 0, -1, outer, outer, 1, no_build=False)
shape(cube_mesh, "Ceiling", "Hall", 0, 0, HALL_HEIGHT, outer, outer, 1, shadows=False)
wall_offset = HALF + OUTER_WALL_THICKNESS / 2.0
for label, x, y, sx, sy in (("Wall_North", wall_offset, 0, OUTER_WALL_THICKNESS, outer),
                            ("Wall_South", -wall_offset, 0, OUTER_WALL_THICKNESS, outer),
                            ("Wall_East", 0, wall_offset, outer, OUTER_WALL_THICKNESS),
                            ("Wall_West", 0, -wall_offset, outer, OUTER_WALL_THICKNESS)):
    shape(cube_mesh, label, "Hall", x, y, 0, sx, sy, HALL_HEIGHT)

# Ruins
for n, p in enumerate(pieces):
    if p["kind"] == "rubble":
        shape(cube_mesh, "Rubble_%03d" % n, "Ruins/Rubble", p["x"], p["y"], -0.15, p["sx"], p["sy"], p["sz"], p["yaw"],
              rng.uniform(-RUBBLE_TILT_DEGREES, RUBBLE_TILT_DEGREES), rng.uniform(-RUBBLE_TILT_DEGREES, RUBBLE_TILT_DEGREES))
    elif p["kind"] == "wall":
        shape(cube_mesh, "BrokenWall_%03d" % n, "Ruins/Walls", p["x"], p["y"], 0, p["sx"], p["sy"], p["sz"], p["yaw"])
    else:
        name = "Pillar_%03d" % n if p["intact"] else "BrokenPillar_%03d" % n
        shape(cylinder_mesh, name, "Ruins/Pillars", p["x"], p["y"], 0, p["sx"], p["sy"], p["sz"])

# Ledges and ramps
angle = math.radians(RAMP_ANGLE_DEGREES)
for n, l in enumerate(ledges):
    kind = "Resource" if l.get("resource") else "Vantage"
    shape(cube_mesh, "Ledge_%02d_%s" % (n, kind), "Ledges", l["x"], l["y"], 0, l["w"], l["d"], l["h"])
    # Ramp: a tilted box whose top face runs from the ledge edge (height h) down to the floor.
    slope = math.hypot(l["run"], l["h"])
    mid_x = l["edge"][0] + l["dir"][0] * l["run"] / 2.0
    mid_y = l["edge"][1] + l["dir"][1] * l["run"] / 2.0
    normal_h, normal_z = l["h"] / slope, l["run"] / slope   # top-face normal (horizontal part along dir)
    center_x = mid_x - l["dir"][0] * normal_h * RAMP_THICKNESS / 2.0
    center_y = mid_y - l["dir"][1] * normal_h * RAMP_THICKNESS / 2.0
    center_z = l["h"] / 2.0 - normal_z * RAMP_THICKNESS / 2.0
    ramp = actors.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(center_x * M, center_y * M, center_z * M),
                                         unreal.Rotator(0, -RAMP_ANGLE_DEGREES, l["yaw"]))
    ramp.static_mesh_component.set_static_mesh(cube_mesh)
    ramp.set_actor_scale3d(unreal.Vector(slope, RAMP_WIDTH, RAMP_THICKNESS))
    ramp.set_actor_label("Ramp_%02d" % n)
    ramp.set_folder_path("Ledges")
    ramp.tags = [NO_BUILD_TAG]

# Gameplay actors
core = actors.spawn_actor_from_class(unreal.load_class(None, CORE_CLASS), unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
core.set_folder_path("Gameplay")
put_bottom_at(core, 0)
start = actors.spawn_actor_from_class(unreal.PlayerStart, unreal.Vector(8 * M, 0, 120), unreal.Rotator(0, 0, 180))
start.set_folder_path("Gameplay")

shelf_class, stone_class = unreal.load_class(None, SHELF_CLASS), unreal.load_class(None, STONE_CLASS)
for n, (kind, x, y, z) in enumerate(props):
    actor = actors.spawn_actor_from_class(shelf_class if kind == "shelf" else stone_class,
                                          unreal.Vector(x * M, y * M, z * M), unreal.Rotator(0, 0, rng.uniform(0, 360)))
    actor.set_actor_label("%s_%03d" % ("Shelf" if kind == "shelf" else "StoneNode", n))
    actor.set_folder_path("Breakables")
    put_bottom_at(actor, z * M)

nav = actors.spawn_actor_from_class(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, (NAV_BOTTOM + NAV_TOP) / 2.0 * M), unreal.Rotator(0, 0, 0))
nav.set_folder_path("Gameplay")
origin, extent = nav.get_actor_bounds(False)
if extent.x > 1:
    nav.set_actor_scale3d(unreal.Vector(HALF * M / extent.x, HALF * M / extent.y, (NAV_TOP - NAV_BOTTOM) / 2.0 * M / extent.z))
origin, extent = nav.get_actor_bounds(False)
unreal.log("L_Ruins nav bounds extent: %s" % extent)

# Lighting: normal daylight through the shadowless ceiling (darkness comes after v1).
sun = actors.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 50 * M), unreal.Rotator(0, -55, 30))
sun.set_folder_path("Lighting")
sky = actors.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 50 * M), unreal.Rotator(0, 0, 0))
sky.light_component.set_editor_property("real_time_capture", True)
sky.set_folder_path("Lighting")
atmosphere = actors.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0), unreal.Rotator(0, 0, 0))
atmosphere.set_folder_path("Lighting")

if not unreal.EditorLoadingAndSavingUtils.save_map(unreal.EditorLevelLibrary.get_editor_world(), MAP_PATH):
    raise RuntimeError("Saving %s failed" % MAP_PATH)
unreal.log("L_Ruins saved: %d ruin pieces, %d ledges, %d breakables" % (len(pieces), len(ledges), len(props)))
