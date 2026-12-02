# build_lighting.py
# Underground lighting for L_Ruins and L_SunkenForge (see Docs/GDD.md, Lighting).
# Removes daylight (sun, sky), adds fixed exposure, a light haze, dim fill lights and light fixtures
# (ALightFixture: torches, braziers, lanterns) plus lava, furnace, statue and Core lights.
# Re-runnable for tuning: everything it adds lives in the "Lighting" outliner folder and is replaced
# on each run. Fixtures can be moved in the editor afterwards (then don't re-run on that map).
# Never touches L_Sandbox.
#
# Run with the editor closed:
#   UnrealEditor-Cmd.exe Test1.uproject -run=pythonscript -script="<path>/Scripts/build_lighting.py"

import math

import unreal

M = 100.0
MAPS = ["/Game/Levels/L_Ruins", "/Game/Levels/L_SunkenForge"]

# ---------------------------------------------------------------- tuning
EXPOSURE_EV100 = -2.0          # fixed exposure (lower = brighter image)
FOG_DENSITY = 0.012
FOG_FALLOFF = 0.06
FOG_COLOR = (0.06, 0.04, 0.025)
WARM = (1.0, 0.62, 0.32)
BRIGHTNESS = 0.1               # every light below is scaled by this (designer, three times: "all lights dimmer")
FILL = {"candelas": 45.0, "radius": 6000.0, "color": (1.0, 0.78, 0.55)}
TORCH = {"candelas": 18.0, "radius": 900.0, "flame": (24.0, 36.0), "offset": (26.0, 0.0, 42.0)}
BRAZIER = {"candelas": 45.0, "radius": 1500.0, "flame": (55.0, 70.0), "offset": (0.0, 0.0, 125.0), "burn": 15.0}
LANTERN = {"candelas": 12.0, "radius": 700.0, "flame": (12.0, 18.0), "offset": (0.0, 0.0, -110.0)}
LAVA_LIGHT = {"candelas": 60.0, "radius": 1800.0, "color": (1.0, 0.35, 0.08)}
FURNACE_LIGHT = {"candelas": 40.0, "radius": 1200.0, "color": (1.0, 0.45, 0.15)}
CORE_LIGHT = {"candelas": 25.0, "radius": 1800.0, "color": (0.35, 0.75, 1.0)}
STATUE_SPOT = {"candelas": 120.0, "radius": 2500.0, "cone": 28.0, "color": (1.0, 0.75, 0.5)}

actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
meshes = {n: unreal.load_asset("/Game/Art/Meshes/" + n) for n in ("SM_WallTorch", "SM_Brazier", "SM_Lantern")}
REMOVE_CLASSES = (unreal.DirectionalLight, unreal.SkyLight, unreal.SkyAtmosphere, unreal.ExponentialHeightFog,
                  unreal.PostProcessVolume, unreal.PointLight, unreal.SpotLight, unreal.LightFixture)


def V(x, y, z):
    return unreal.Vector(x * M, y * M, z * M)


def set_light(component, candelas, radius, color, shadows):
    component.set_editor_property("intensity_units", unreal.LightUnits.CANDELAS)
    component.set_intensity(candelas * BRIGHTNESS)
    component.set_attenuation_radius(radius)
    component.set_light_color(unreal.LinearColor(color[0], color[1], color[2], 1.0))
    component.set_cast_shadows(shadows)


def fixture(kind, label, x, y, z, yaw=0.0, shadows=False):
    preset = {"torch": TORCH, "brazier": BRAZIER, "lantern": LANTERN}[kind]
    mesh = {"torch": "SM_WallTorch", "brazier": "SM_Brazier", "lantern": "SM_Lantern"}[kind]
    actor = actors.spawn_actor_from_class(unreal.LightFixture, V(x, y, z), unreal.Rotator(0, 0, yaw))
    actor.get_editor_property("mesh").set_static_mesh(meshes[mesh])
    offset = unreal.Vector(*preset["offset"])
    actor.set_editor_property("flame_size", unreal.Vector2D(*preset["flame"]))
    actor.set_editor_property("flame_offset", offset)
    actor.set_editor_property("flicker_amount", 0.05)
    actor.set_editor_property("burn_damage_per_second", preset.get("burn", 0.0))   # standing on a brazier burns
    light = actor.get_editor_property("light")
    light.set_editor_property("relative_location", offset)
    set_light(light, preset["candelas"], preset["radius"], WARM, shadows)
    actor.set_actor_label(label)
    actor.set_folder_path("Lighting/Fixtures")
    return actor


def point_light(label, x, y, z, preset, shadows=False, folder="Lighting/Glow"):
    actor = actors.spawn_actor_from_class(unreal.PointLight, V(x, y, z), unreal.Rotator(0, 0, 0))
    set_light(actor.point_light_component, preset["candelas"], preset["radius"], preset["color"], shadows)
    actor.set_actor_label(label)
    actor.set_folder_path(folder)
    return actor


def spot_light(label, position, target, preset, shadows=True):
    dx, dy, dz = target[0] - position[0], target[1] - position[1], target[2] - position[2]
    rotation = unreal.Rotator(0, math.degrees(math.atan2(dz, math.hypot(dx, dy))), math.degrees(math.atan2(dy, dx)))
    actor = actors.spawn_actor_from_class(unreal.SpotLight, V(*position), rotation)
    component = actor.spot_light_component
    set_light(component, preset["candelas"], preset["radius"], preset["color"], shadows)
    component.set_outer_cone_angle(preset["cone"])
    component.set_inner_cone_angle(preset["cone"] * 0.6)
    actor.set_actor_label(label)
    actor.set_folder_path("Lighting/Glow")


def base_setup(fill_points):
    """Removes daylight and old lighting, adds exposure, haze and dim fill lights."""
    for actor in actors.get_all_level_actors():
        if isinstance(actor, REMOVE_CLASSES) or str(actor.get_folder_path()).startswith("Lighting"):
            actors.destroy_actor(actor)

    volume = actors.spawn_actor_from_class(unreal.PostProcessVolume, V(0, 0, 0), unreal.Rotator(0, 0, 0))
    volume.set_editor_property("unbound", True)
    settings = volume.get_editor_property("settings")
    for key, value in (("auto_exposure_min_brightness", EXPOSURE_EV100), ("auto_exposure_max_brightness", EXPOSURE_EV100)):
        settings.set_editor_property("override_" + key, True)
        settings.set_editor_property(key, value)
    volume.set_editor_property("settings", settings)
    volume.set_actor_label("Exposure")
    volume.set_folder_path("Lighting")

    fog = actors.spawn_actor_from_class(unreal.ExponentialHeightFog, V(0, 0, 0), unreal.Rotator(0, 0, 0))
    fog_component = fog.get_editor_property("component")
    fog_component.set_editor_property("fog_density", FOG_DENSITY)
    fog_component.set_editor_property("fog_height_falloff", FOG_FALLOFF)
    fog_component.set_editor_property("fog_inscattering_luminance", unreal.LinearColor(*FOG_COLOR, 1.0))
    fog.set_actor_label("Haze")
    fog.set_folder_path("Lighting")

    for i, (x, y, z) in enumerate(fill_points):
        point_light("Fill_%d" % i, x, y, z, FILL, folder="Lighting/Fill")


def wall_torches(prefix, half, height, step, span, blockers, skip=lambda wall, t: False):
    """Torches on the inside of the four walls, every `step` m, moved aside if something is in the way."""
    walls = (("E", lambda t: (half - 0.05, t), 180.0), ("W", lambda t: (-half + 0.05, t), 0.0),
             ("N", lambda t: (t, half - 0.05), -90.0), ("S", lambda t: (t, -half + 0.05), 90.0))
    count = 0
    for name, at, yaw in walls:
        t = -span
        while t <= span + 0.01:
            if skip(name, t):
                t += step
                continue
            for shift in (0, 3, -3, 6, -6):
                x, y = at(t + shift)
                if not any(b[0] - 1.0 <= x <= b[1] + 1.0 and b[2] - 1.0 <= y <= b[3] + 1.0 and b[4] <= height + 1.0 for b in blockers):
                    fixture("torch", "Torch_%s_%s_%d" % (prefix, name, count), x, y, height, yaw)
                    count += 1
                    break
            t += step
    return count


def actor_boxes(prefixes):
    boxes = []
    for actor in actors.get_all_level_actors():
        if actor.get_actor_label().split("_")[0] in prefixes:
            origin, extent = actor.get_actor_bounds(False)
            boxes.append(((origin.x - extent.x) / M, (origin.x + extent.x) / M, (origin.y - extent.y) / M,
                          (origin.y + extent.y) / M, (origin.z - extent.z) / M, actor))
    return boxes


def save(path):
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, path):
        raise RuntimeError("Saving %s failed" % path)


# ---------------------------------------------------------------- L_Ruins

def light_ruins():
    unreal.EditorLoadingAndSavingUtils.load_map(MAPS[0])
    base_setup([(-25, -25, 15), (25, -25, 15), (-25, 25, 15), (25, 25, 15)])

    for i, angle in enumerate((45, 135, 225, 315)):
        a = math.radians(angle)
        fixture("brazier", "Brazier_Ring_%d" % i, 12 * math.cos(a), 12 * math.sin(a), 0, shadows=True)

    blockers = actor_boxes({"Rubble", "BrokenWall", "Pillar", "BrokenPillar", "Ledge", "Ramp"})
    torches = wall_torches("Ruins", 50.0, 3.5, 15.0, 45.0, blockers)

    ledges = [b for b in actor_boxes({"Ledge"}) if "Resource" in b[5].get_actor_label()]
    for i, (x0, x1, y0, y1, z0, ledge) in enumerate(ledges):
        origin, extent = ledge.get_actor_bounds(False)
        fixture("brazier", "Brazier_Ledge_%d" % i, x0 + (x1 - x0) * 0.85, y0 + (y1 - y0) * 0.85, (origin.z + extent.z) / M)

    # floor braziers out in the ruins, moved aside if a piece is in the way
    for i in range(8):
        a = math.radians(22.5 + 45 * i)
        for radius in (32, 28, 36, 25, 40):
            x, y = radius * math.cos(a), radius * math.sin(a)
            if not any(b[0] - 1.5 <= x <= b[1] + 1.5 and b[2] - 1.5 <= y <= b[3] + 1.5 for b in blockers):
                fixture("brazier", "Brazier_Floor_%d" % i, x, y, 0)
                break

    point_light("CoreLight", 0, 0, 2.5, CORE_LIGHT)
    save(MAPS[0])
    unreal.log_warning("LIGHT L_Ruins: %d torches, %d ledge braziers, 4 ring braziers" % (torches, len(ledges)))


# ---------------------------------------------------------------- L_SunkenForge

def light_forge():
    unreal.EditorLoadingAndSavingUtils.load_map(MAPS[1])
    base_setup([(-25, -25, 20), (25, -25, 20), (-25, 25, 20), (25, 25, 20)])

    for i, angle in enumerate((45, 135, 225, 315)):
        a = math.radians(angle)
        fixture("brazier", "Brazier_Dais_%d" % i, 18 * math.cos(a), 18 * math.sin(a), 4, shadows=True)

    for i in range(8):
        a = math.radians(22.5 + 45 * i)
        point_light("LavaGlow_%d" % i, 30.5 * math.cos(a), 30.5 * math.sin(a), -4.5, LAVA_LIGHT)

    for i, (x, y) in enumerate(((-25, 55.9), (0, 55.9), (25, 55.9), (-40, -55.9), (40, -55.9))):
        point_light("FurnaceGlow_%d" % i, x, y, 1.8, FURNACE_LIGHT, shadows=(i == 1))

    # torches above the galleries (E/W/N walls) and low on the south wall
    count = 0
    for i, y in enumerate((-40, -20, 0, 20, 40)):
        fixture("torch", "Torch_E_%d" % i, 59.95, y, 9.5, 180)
        fixture("torch", "Torch_W_%d" % i, -59.95, y, 9.5, 0)
        count += 2
    for i, x in enumerate((-40, -20, 0, 20, 40)):
        fixture("torch", "Torch_N_%d" % i, x, 59.95, 9.5, -90)
        count += 1
    for i, x in enumerate((-52, -25, 0, 25, 52)):
        fixture("torch", "Torch_S_%d" % i, x, -59.95, 4.5, 90)
        count += 1

    # lanterns hanging under the galleries and the north walkway
    lanterns = [(sx * 57, y) for sx in (-1, 1) for y in (-48, -24, 0, 24, 48)] + [(x, 57) for x in (-36, -12, 12, 36)]
    for i, (x, y) in enumerate(lanterns):
        fixture("lantern", "Lantern_%d" % i, x, y, 6.2)

    # statues lit from the floor in front of them
    for sx in (-1, 1):
        for sy in (-1, 1):
            statue = (sx * 46, sy * 46, 8.0)
            spot_light("StatueLight_%d_%d" % (sx, sy), (sx * 39, sy * 39, 2.5), statue, STATUE_SPOT)

    # braziers at the foot of the statue terrace stairs and beside the forge pits
    for sx in (-1, 1):
        for sy in (-1, 1):
            fixture("brazier", "Brazier_Terrace_%d_%d" % (sx, sy), sx * 41.5, sy * 34.5, 0)
    for i, x in enumerate((-15, 15)):
        fixture("brazier", "Brazier_Pit_%d" % i, x + (-10 if x < 0 else 10), -43.0, 0)

    # floor braziers on both sides of every bridge entrance: the way to the Core is always lit
    for angle in (0, 90, 180, 270):
        for side in (-1, 1):
            a = math.radians(angle) + side * math.atan2(5.0, 40.0)
            fixture("brazier", "Brazier_Bridge_%d_%d" % (angle, side), 40.3 * math.cos(a), 40.3 * math.sin(a), 0)

    point_light("CoreLight", 0, 0, 6.5, CORE_LIGHT)
    save(MAPS[1])
    unreal.log_warning("LIGHT L_SunkenForge: %d torches, %d lanterns" % (count, len(lanterns)))


light_ruins()
light_forge()
