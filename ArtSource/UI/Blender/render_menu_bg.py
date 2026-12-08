# Main menu background (UI_ArtStyle.md §8.1, ArtStyle_v2 §8): the style-test car at golden hour in the wasteland.
# Run headless; the source .blend is opened but never saved:
#   blender -b "<...>/Musclecar4_StyleTest_v2.blend" -P render_menu_bg.py -- --out <png> [--percent 25] [--samples 64]
# Haze is done in the materials (distance to camera -> dusty horizon colour): a world volume turned the frame black
# on the target GPU and costs minutes per frame.
import math
import random
import sys

import bpy
from mathutils import Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


OUT = arg("--out", "//T_UI_Menu_Background.png")
PERCENT = int(arg("--percent", "100"))
SAMPLES = int(arg("--samples", "64"))


def linear(hex_color):
    h = hex_color.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c) + (1.0,)


SUN_COLOR = linear("#FFB97A")[:3]
SUN_ELEVATION = float(arg("--sun-elevation", "8"))  # ArtStyle_v2 §8: low warm sun
SUN_AZIMUTH = float(arg("--sun-azimuth", "100"))  # world degrees from +Y toward +X; 100 = on the nose: warm front, cold side, cold sky behind
SUN_STRENGTH = 7.0
SKY_STRENGTH = 0.2       # cold fill
HAZE = linear("#CDB9A0")  # dusty horizon, close to the sky at the horizon
HAZE_STRENGTH = 0.8
HAZE_NEAR, HAZE_FAR = 40.0, 1400.0

scene = bpy.context.scene
random.seed(7)


def hazed_material(name, colors, roughness=0.95, noise_scale=None):
    """Principled surface that fades into an emissive haze colour with distance to the camera."""
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nodes, links = nt.nodes, nt.links
    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = roughness
    if noise_scale:
        tex = nodes.new("ShaderNodeTexNoise")
        tex.inputs["Scale"].default_value = noise_scale
        links.new(nodes.new("ShaderNodeNewGeometry").outputs["Position"], tex.inputs["Vector"])
        tex.inputs["Detail"].default_value = 3.0
        ramp = nodes.new("ShaderNodeValToRGB")
        ramp.color_ramp.elements[0].color = colors[0]
        ramp.color_ramp.elements[1].color = colors[1]
        links.new(tex.outputs["Fac"], ramp.inputs["Fac"])
        links.new(ramp.outputs["Color"], bsdf.inputs["Base Color"])
    else:
        bsdf.inputs["Base Color"].default_value = colors[0]
    cam = nodes.new("ShaderNodeCameraData")
    rng = nodes.new("ShaderNodeMapRange")
    rng.inputs["From Min"].default_value = HAZE_NEAR
    rng.inputs["From Max"].default_value = HAZE_FAR
    rng.inputs["To Max"].default_value = 0.94
    rng.interpolation_type = "SMOOTHSTEP"
    links.new(cam.outputs["View Distance"], rng.inputs["Value"])
    fog = nodes.new("ShaderNodeEmission")
    fog.inputs["Color"].default_value = HAZE
    fog.inputs["Strength"].default_value = HAZE_STRENGTH
    mix = nodes.new("ShaderNodeMixShader")
    links.new(rng.outputs["Result"], mix.inputs["Fac"])
    links.new(bsdf.outputs["BSDF"], mix.inputs[1])
    links.new(fog.outputs["Emission"], mix.inputs[2])
    links.new(mix.outputs["Shader"], nodes.get("Material Output").inputs["Surface"])
    return mat


def box(name, location, size, mat, rot_z=0.0):
    bpy.ops.mesh.primitive_cube_add(location=location)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (size[0] / 2, size[1] / 2, size[2] / 2)
    obj.rotation_euler.z = rot_z
    obj.data.materials.append(mat)
    return obj


# --- ground: warm sand instead of the grey test floor, fading into the haze
ground = scene.objects["ST_Ground"]
# Replace the single test quad with a dune field: flat around the car, rolling dunes further out that the low
# sun lights warm on one side and leaves cold on the other.
import bmesh
from mathutils import noise
dunes = bmesh.new()
bmesh.ops.create_grid(dunes, x_segments=260, y_segments=260, size=2000.0)
for v in dunes.verts:
    d = math.hypot(v.co.x, v.co.y)
    ramp = min(1.0, max(0.0, (d - 25.0) / 220.0))
    ramp = ramp * ramp * (3 - 2 * ramp)
    h = noise.noise(Vector((v.co.x / 180.0, v.co.y / 140.0, 0.3))) * 7.0 + noise.noise(Vector((v.co.x / 55.0, v.co.y / 40.0, 1.7))) * 1.6
    v.co.z = max(-1.0, h) * ramp
dunes.to_mesh(ground.data)
dunes.free()
ground.data.shade_smooth() if hasattr(ground.data, "shade_smooth") else None
ground.scale = (1.0, 1.0, 1.0)
sand_material = hazed_material("BG_Sand", (linear("#C2A47C"), linear("#9C7F5C")), 0.95, noise_scale=0.02)
print("GROUND SLOTS", [(slot.link, slot.material.name if slot.material else None) for slot in ground.material_slots])
for slot in ground.material_slots:
    slot.link = "OBJECT"
    slot.material = sand_material
if not ground.material_slots:
    ground.data.materials.append(sand_material)

# --- world: physical sky at the same sun angle, dusty air
world = scene.world
nt = world.node_tree
for node in list(nt.nodes):
    if node.type != "OUTPUT_WORLD":
        nt.nodes.remove(node)
sky = nt.nodes.new("ShaderNodeTexSky")
sky.sky_type = "MULTIPLE_SCATTERING"
sky.sun_disc = False
sky.sun_elevation = math.radians(SUN_ELEVATION)
sky.sun_rotation = math.radians(SUN_AZIMUTH)
for prop, value in (("aerosol_density", 4.0), ("air_density", 1.2)):
    if hasattr(sky, prop):
        setattr(sky, prop, value)
background = nt.nodes.new("ShaderNodeBackground")
background.inputs["Strength"].default_value = SKY_STRENGTH
nt.links.new(sky.outputs["Color"], background.inputs["Color"])
nt.links.new(background.outputs["Background"], nt.nodes["World Output"].inputs["Surface"])

# --- sun lamp matching the sky
sun_data = bpy.data.lights.new("BG_Sun", "SUN")
sun_data.energy = SUN_STRENGTH
sun_data.color = SUN_COLOR
sun_data.angle = math.radians(1.5)
sun = bpy.data.objects.new("BG_Sun", sun_data)
scene.collection.objects.link(sun)
el, az = math.radians(SUN_ELEVATION), math.radians(SUN_AZIMUTH)
to_sun = Vector((math.sin(az) * math.cos(el), math.cos(az) * math.cos(el), math.sin(el)))
sun.rotation_euler = (-to_sun).to_track_quat("-Z", "Y").to_euler()

import bmesh

# --- the world beyond: separate mesas far out in the haze, gaps of horizon between them; a line of old poles.
# In this camera a positive angle offset from the view direction goes screen-left, a negative one screen-right.
rock = hazed_material("BG_Rock", (linear("#8A5A3C"),), 1.0)
ruin = hazed_material("BG_Ruin", (linear("#3A322C"),), 0.9)
view_angle = math.degrees(math.atan2(-0.66, -0.75))
def mesa(name, center, radius, height, seed):
    """Butte: an irregular footprint, near-vertical walls in two tiers, a talus apron at the base."""
    rnd = random.Random(seed)
    bm = bmesh.new()
    rings = [(-2.0, 1.35), (height * 0.18, 1.08), (height * 0.55, 1.0), (height * 0.62, 0.82), (height, 0.76)]
    segments = 28
    phase = [rnd.uniform(0, 6.28) for _ in range(3)]
    loops = []
    for z, scale in rings:
        loop = []
        for k in range(segments):
            a = k / segments * math.tau
            wobble = 1 + 0.18 * math.sin(2 * a + phase[0]) + 0.1 * math.sin(5 * a + phase[1]) + 0.05 * math.sin(9 * a + phase[2])
            r = radius * scale * wobble * (1 + rnd.uniform(-0.03, 0.03))
            loop.append(bm.verts.new((center[0] + math.cos(a) * r, center[1] + math.sin(a) * r, z + rnd.uniform(-0.6, 0.6))))
        loops.append(loop)
    for lower, upper in zip(loops, loops[1:]):
        for k in range(segments):
            bm.faces.new((lower[k], lower[(k + 1) % segments], upper[(k + 1) % segments], upper[k]))
    bm.faces.new(loops[-1])
    mesh = bpy.data.meshes.new(name)
    bm.to_mesh(mesh)
    bm.free()
    obj = bpy.data.objects.new(name, mesh)
    scene.collection.objects.link(obj)
    obj.data.materials.append(rock)
    return obj


for i, offset in enumerate((-58, -40, -22, -6, 9, 24, 44, 62)):
    a = math.radians(view_angle + offset + random.uniform(-4, 4))
    d = random.uniform(650, 1100)
    mesa(f"BG_Mesa{i}", (math.cos(a) * d, math.sin(a) * d), random.uniform(35, 85), random.uniform(28, 70), i * 13 + 1)
for i in range(7):
    d = 22 + i * 26
    box(f"BG_Pole{i}", (-d * 0.75 - 8, -d * 0.66 + 12, 3.5), (0.25, 0.25, 7), ruin)
    box(f"BG_PoleBar{i}", (-d * 0.75 - 8, -d * 0.66 + 12, 6.6), (1.6, 0.18, 0.18), ruin, math.radians(48))

# sand ripples: a bump the low sun can rake across
sand = sand_material
snt = sand.node_tree
ripple = snt.nodes.new("ShaderNodeTexNoise")
ripple.inputs["Scale"].default_value = 1.2
snt.links.new(snt.nodes.new("ShaderNodeNewGeometry").outputs["Position"], ripple.inputs["Vector"])
ripple.inputs["Detail"].default_value = 4.0
bump = snt.nodes.new("ShaderNodeBump")
bump.inputs["Strength"].default_value = 0.35
snt.links.new(ripple.outputs["Fac"], bump.inputs["Height"])
snt.links.new(bump.outputs["Normal"], snt.nodes["Principled BSDF"].inputs["Normal"])

# --- mid-ground, right half only: rocks and a couple of old tyres, so the sand is not empty
dark_rock = hazed_material("BG_DarkRock", (linear("#5A4535"),), 1.0)
rubber = hazed_material("BG_Rubber", (linear("#1E1C1B"),), 0.8)
for i in range(18):
    a = math.radians(view_angle + random.uniform(-62, -2))
    d = random.uniform(9, 80)
    bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=2, location=(math.cos(a) * d, math.sin(a) * d, 0.0))
    r = bpy.context.active_object
    r.name = f"BG_Rock{i}"
    size = random.uniform(0.25, 1.4)
    r.scale = (size * random.uniform(0.8, 1.6), size * random.uniform(0.8, 1.4), size * random.uniform(0.3, 0.6))
    r.rotation_euler = (random.uniform(0, 0.5), random.uniform(0, 0.5), random.uniform(0, 3))
    r.data.materials.append(dark_rock)
for i, (x, y) in enumerate(((-3.6, -2.8), (-4.8, -3.6))):
    bpy.ops.mesh.primitive_torus_add(major_radius=0.36, minor_radius=0.14, location=(x, y, 0.14))
    t = bpy.context.active_object
    t.name = f"BG_Tyre{i}"
    t.rotation_euler.z = random.uniform(0, 3)
    t.data.materials.append(rubber)

# --- camera: low 3/4 front-left, the car in the right half, the left third calm for the menu
cam_data = bpy.data.cameras.new("BG_Cam")
cam_data.lens = 42
cam_data.shift_x = -0.24
cam_data.clip_end = 5000.0
cam = bpy.data.objects.new("BG_Cam", cam_data)
scene.collection.objects.link(cam)
cam.location = (8.9, 6.6, 0.95)
target = Vector((0.2, 0.0, 0.85))
cam.rotation_euler = (target - cam.location).to_track_quat("-Z", "Y").to_euler()
scene.camera = cam

# --- render
scene.render.engine = "BLENDER_EEVEE"
scene.eevee.taa_render_samples = SAMPLES
scene.eevee.use_raytracing = True
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.view_settings.exposure = float(arg("--exposure", "0.15"))
scene.render.resolution_x = 3840
scene.render.resolution_y = 2160
scene.render.resolution_percentage = PERCENT
scene.render.film_transparent = False
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGB"
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("WROTE", OUT)
