# Garage shopkeeper portrait (UI_ArtStyle.md §8.3/§12, ArtStyle_v2 §9): a junk robot built from simple parts.
#   blender -b --factory-startup -P build_robot.py -- --out <png> [--size 600] [--samples 128]
import math
import sys

import bpy
from mathutils import Vector

ARGS = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []


def arg(name, default):
    return ARGS[ARGS.index(name) + 1] if name in ARGS else default


OUT = arg("--out", "//T_UI_Garage_Shopkeeper.png")
SIZE = int(arg("--size", "600"))
SAMPLES = int(arg("--samples", "128"))


def linear(hex_color):
    h = hex_color.lstrip("#")
    c = [int(h[i:i + 2], 16) / 255 for i in (0, 2, 4)]
    return tuple(x / 12.92 if x <= 0.04045 else ((x + 0.055) / 1.055) ** 2.4 for x in c) + (1.0,)


bpy.ops.wm.read_factory_settings(use_empty=True)
scene = bpy.context.scene


def painted(name, paint, roughness=0.55, wear=0.6):
    """Paint over primer over steel: worn where the edges are convex (Bevel vs true normal), dirt in the cavities."""
    mat = bpy.data.materials.new(name)
    nt = mat.node_tree
    nodes, links = nt.nodes, nt.links
    bsdf = nodes.get("Principled BSDF")
    bsdf.inputs["Roughness"].default_value = roughness
    bevel = nodes.new("ShaderNodeBevel")
    bevel.samples = 8
    bevel.inputs["Radius"].default_value = 0.05
    geo = nodes.new("ShaderNodeNewGeometry")
    dot = nodes.new("ShaderNodeVectorMath")
    dot.operation = "DOT_PRODUCT"
    links.new(bevel.outputs["Normal"], dot.inputs[0])
    links.new(geo.outputs["Normal"], dot.inputs[1])
    edge = nodes.new("ShaderNodeMapRange")
    edge.inputs["From Min"].default_value = 0.9995
    edge.inputs["From Max"].default_value = 0.975
    links.new(dot.outputs["Value"], edge.inputs["Value"])
    noise = nodes.new("ShaderNodeTexNoise")
    noise.inputs["Scale"].default_value = 9.0
    noise.inputs["Detail"].default_value = 6.0
    breakup = nodes.new("ShaderNodeMath")
    breakup.operation = "MULTIPLY"
    links.new(edge.outputs["Result"], breakup.inputs[0])
    links.new(noise.outputs["Fac"], breakup.inputs[1])
    mask = nodes.new("ShaderNodeMapRange")
    mask.inputs["From Min"].default_value = 0.42 * wear
    mask.inputs["From Max"].default_value = 0.46 * wear
    links.new(breakup.outputs["Value"], mask.inputs["Value"])
    mix = nodes.new("ShaderNodeMix")
    mix.data_type = "RGBA"
    mix.inputs["A"].default_value = paint
    mix.inputs["B"].default_value = linear("#A39B8C")  # primer under the chips
    links.new(mask.outputs["Result"], mix.inputs["Factor"])
    ao = nodes.new("ShaderNodeAmbientOcclusion")
    ao.inputs["Distance"].default_value = 0.06
    dirt = nodes.new("ShaderNodeMix")
    dirt.data_type = "RGBA"
    dirt.blend_type = "MULTIPLY"
    dirt.inputs["Factor"].default_value = 0.55
    links.new(mix.outputs["Result"], dirt.inputs["A"])
    links.new(ao.outputs["AO"], dirt.inputs["B"])
    links.new(dirt.outputs["Result"], bsdf.inputs["Base Color"])
    return mat


def metal(name, color, roughness=0.38):
    mat = bpy.data.materials.new(name)
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = linear(color)
    bsdf.inputs["Metallic"].default_value = 1.0
    bsdf.inputs["Roughness"].default_value = roughness
    return mat


def glow(name, color, strength):
    mat = bpy.data.materials.new(name)
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = linear(color)
    bsdf.inputs["Emission Color"].default_value = linear(color)
    bsdf.inputs["Emission Strength"].default_value = strength
    bsdf.inputs["Roughness"].default_value = 0.1
    return mat


TEAL = painted("R_Teal", linear("#57716E"))
RED = painted("R_Red", linear("#7E2318"), wear=0.75)
BARE = painted("R_Bare", linear("#7B6C5E"), 0.6, wear=0.4)
DARK = painted("R_Dark", linear("#2B2928"), 0.5, wear=0.5)
STEEL = metal("R_Steel", "#8A8E8F")
LAMP = glow("R_Lamp", "#FFC46A", 5.0)


def bevelled(obj, width=0.012, segments=3):
    mod = obj.modifiers.new("Bevel", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    bpy.ops.object.shade_smooth()
    return obj


def cube(name, loc, size, mat, rot=(0, 0, 0), bevel=0.012):
    bpy.ops.mesh.primitive_cube_add(location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.name = name
    obj.scale = (size[0] / 2, size[1] / 2, size[2] / 2)
    bpy.ops.object.transform_apply(scale=True)
    obj.data.materials.append(mat)
    return bevelled(obj, bevel)


def cyl(name, loc, radius, depth, mat, rot=(0, 0, 0), verts=32, bevel=0.006):
    bpy.ops.mesh.primitive_cylinder_add(vertices=verts, radius=radius, depth=depth, location=loc, rotation=rot)
    obj = bpy.context.active_object
    obj.name = name
    obj.data.materials.append(mat)
    return bevelled(obj, bevel, 2)


def bolt(loc, normal_rot, r=0.014):
    cyl("Bolt", loc, r, 0.012, STEEL, normal_rot, 6, 0.002)


X90 = (math.radians(90), 0, 0)

# torso and shoulders (bust): bare steel with a red patch plate
cube("Torso", (0, 0, 0.22), (0.78, 0.46, 0.44), BARE, bevel=0.03)
cube("ChestPlate", (0, -0.235, 0.27), (0.42, 0.03, 0.24), RED, bevel=0.008)
for x in (-0.18, 0.18):
    for z in (0.18, 0.36):
        bolt((x, -0.252, z), X90)
for side in (-1, 1):
    cyl(f"Shoulder{side}", (side * 0.44, 0, 0.38), 0.12, 0.14, DARK, (0, math.radians(90), 0), 24, 0.01)

# neck: two pistons and a centre column
cyl("NeckColumn", (0, 0, 0.53), 0.07, 0.2, DARK)
for side in (-1, 1):
    cyl(f"Piston{side}", (side * 0.13, 0.02, 0.53), 0.025, 0.22, STEEL, (0, math.radians(side * 12), 0), 16)
    cyl(f"PistonSleeve{side}", (side * 0.125, 0.02, 0.47), 0.034, 0.1, DARK, (0, math.radians(side * 12), 0), 16)

# head: a squat fuel tank on its side, teal paint
head_z = 0.84
cyl("HeadTank", (0, 0, head_z), 0.24, 0.52, TEAL, (0, math.radians(90), 0), 48, 0.02)
for x in (-0.255, 0.255):
    cyl("TankRim", (x, 0, head_z), 0.245, 0.03, DARK, (0, math.radians(90), 0), 48, 0.006)
cyl("TankCap", (0.12, 0, head_z + 0.25), 0.05, 0.05, STEEL, (0, 0, 0), 24)

# one eye: a lamp in a steel bezel, off-centre
eye = (-0.07, -0.215, head_z + 0.04)
cyl("EyeBezel", eye, 0.085, 0.07, STEEL, X90, 40, 0.008)
cyl("EyeLamp", (eye[0], eye[1] - 0.03, eye[2]), 0.062, 0.03, LAMP, X90, 40, 0.004)
bpy.ops.mesh.primitive_torus_add(major_radius=0.084, minor_radius=0.012, location=(eye[0], eye[1] - 0.04, eye[2]), rotation=X90)
bpy.context.active_object.data.materials.append(DARK)
# small blanked-off second eye socket, welded shut
cube("EyePlate", (0.12, -0.232, head_z + 0.05), (0.1, 0.012, 0.07), BARE, bevel=0.006)
for x in (0.085, 0.155):
    bolt((x, -0.24, head_z + 0.05), X90, 0.009)

# jaw: a red plate hanging on two bolts, slightly open
cube("Jaw", (0, -0.2, head_z - 0.19), (0.36, 0.05, 0.12), RED, (math.radians(-12), 0, 0), 0.01)
for x in (-0.15, 0.15):
    bolt((x, -0.232, head_z - 0.15), X90, 0.016)
for k in range(5):
    cube("Grille", (-0.1 + k * 0.05, -0.23, head_z - 0.2), (0.022, 0.02, 0.05), DARK, (math.radians(-12), 0, 0), 0.004)

# antenna
cyl("AntennaBase", (-0.16, 0.02, head_z + 0.25), 0.03, 0.04, DARK)
cyl("Antenna", (-0.19, 0.02, head_z + 0.43), 0.008, 0.36, STEEL, (0, math.radians(-10), 0), 8, 0.0)
bpy.ops.mesh.primitive_uv_sphere_add(radius=0.022, location=(-0.222, 0.02, head_z + 0.61))
bpy.context.active_object.data.materials.append(RED)

# stencil number on the tank, bone paint
bpy.ops.object.text_add(location=(0.2, -0.205, head_z - 0.06), rotation=(math.radians(90), 0, 0))
label = bpy.context.active_object
label.data.body = "07"
label.data.size = 0.11
label.data.extrude = 0.001
label.data.align_x = "CENTER"
label.data.materials.append(painted("R_Stencil", linear("#D9CEB8"), 0.7, wear=0.9))

# a slight head tilt toward the camera: character, not a mugshot
pivot = bpy.data.objects.new("HeadPivot", None)
scene.collection.objects.link(pivot)
pivot.location = (0, 0, head_z - 0.2)
bpy.context.view_layer.update()
for obj in list(scene.objects):
    if obj.type in {"MESH", "FONT"} and obj.location.z > head_z - 0.3 and not obj.name.startswith(("Shoulder", "Torso", "Chest", "Neck", "Piston")):
        obj.parent = pivot
        obj.matrix_parent_inverse = pivot.matrix_world.inverted()
pivot.rotation_euler = (math.radians(4), math.radians(-7), math.radians(-14))

# --- light: warm key upper left, cold sky fill, cool rim from the back right (ArtStyle_v2 §8)
world = bpy.data.worlds.new("R_World")
scene.world = world
world.node_tree.nodes["Background"].inputs["Color"].default_value = linear("#8DA2C0")
world.node_tree.nodes["Background"].inputs["Strength"].default_value = 0.45
sun = bpy.data.objects.new("R_Key", bpy.data.lights.new("R_Key", "SUN"))
sun.data.energy = 4.0
sun.data.color = linear("#FFC98A")[:3]
sun.data.angle = math.radians(4)
sun.rotation_euler = (math.radians(55), 0, math.radians(-40))
scene.collection.objects.link(sun)
rim = bpy.data.objects.new("R_Rim", bpy.data.lights.new("R_Rim", "AREA"))
rim.data.energy = 120.0
rim.data.size = 1.0
rim.data.color = linear("#BFD3F0")[:3]
rim.location = (1.2, 1.3, 1.5)
rim.rotation_euler = (Vector((0, 0, 0.8)) - rim.location).to_track_quat("-Z", "Y").to_euler()
scene.collection.objects.link(rim)

# --- camera: 3/4 portrait from the left, bust framing
cam = bpy.data.objects.new("R_Cam", bpy.data.cameras.new("R_Cam"))
cam.data.lens = 62
cam.location = (-1.25, -3.3, 1.12)
cam.rotation_euler = (Vector((0.04, 0.0, 0.76)) - cam.location).to_track_quat("-Z", "Y").to_euler()
scene.collection.objects.link(cam)
scene.camera = cam

scene.render.engine = "CYCLES"
scene.cycles.samples = SAMPLES
scene.cycles.use_denoising = True
scene.cycles.max_bounces = 4
scene.render.film_transparent = True
scene.render.resolution_x = SIZE
scene.render.resolution_y = SIZE
scene.view_settings.view_transform = "AgX"
scene.view_settings.look = "AgX - Medium High Contrast"
scene.render.image_settings.file_format = "PNG"
scene.render.image_settings.color_mode = "RGBA"
scene.render.filepath = OUT
bpy.ops.render.render(write_still=True)
print("WROTE", OUT)
