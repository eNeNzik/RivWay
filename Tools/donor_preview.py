"""Render the cut donor FBXs with the production wheels at the game sockets.

Blender --background --factory-startup --python-exit-code 1 --python Tools/donor_preview.py -- GT3 --review
Omit keys to render all portraits. Optional diagnostic views stay in Saved/Tests.
"""
import argparse
import json
from math import pi
from pathlib import Path
import sys

import bpy
from mathutils import Vector as V

sys.path.insert(0, str(Path(__file__).resolve().parent))
from fleet import FRAMES, models, wheel_id
from kit import Kit, OUT, init, typeface

DONORS = OUT / 'Donors'
REVIEW = OUT.parent / 'Tests' / 'DonorReview'
RECIPES = models()


def point(obj, target):
    obj.rotation_euler = (V(target) - obj.location).to_track_quat('-Z', 'Y').to_euler()


def studio():
    init()
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    prefs = bpy.context.preferences.addons['cycles'].preferences
    if 'OPTIX' in {name for name, *_ in prefs.get_device_types(bpy.context)}:
        prefs.compute_device_type = 'OPTIX'
        prefs.refresh_devices()
        if any(device.type == 'OPTIX' for device in prefs.devices):
            for device in prefs.devices:
                device.use = device.type == 'OPTIX'
            scene.cycles.device = 'GPU'
    scene.cycles.max_bounces = 4
    print('Cycles device', scene.cycles.device, flush=True)
    scene.cycles.use_denoising = True
    scene.render.resolution_percentage = 100
    scene.render.film_transparent = True
    scene.render.image_settings.file_format = 'PNG'
    scene.render.image_settings.color_mode = 'RGBA'
    scene.world = bpy.data.worlds.new('Pearl')
    scene.world.color = (.437, .453, .482)
    scene.view_settings.view_transform = 'AgX'
    scene.view_settings.look = 'AgX - Medium High Contrast'
    # Identical lighting, framing and units to fleet_preview.py.
    for pos, width, height, power, rgb in (
        ((440, 114, 623), 538, 101, 4300000, (1., .935, .866)),
        ((-356, 218, 512), 609, 87, 3960000, (.778, .911, 1)),
        ((0, 649, 288), 712, 82, 3740000, (.911, .932, 1.)),
        ((-118, -448, 461), 661, 191, 6600000, (1., 1., 1.)),
        ((17, 17, 1007), 543, 354, 1800000, (1., 1., 1.)),
    ):
        lamp = bpy.data.lights.new('Strip', 'AREA')
        lamp.energy, lamp.color, lamp.shape = power, rgb, 'RECTANGLE'
        lamp.size, lamp.size_y = width, height
        obj = bpy.data.objects.new('Softbox', lamp)
        scene.collection.objects.link(obj)
        obj.location = pos
        point(obj, (0, 0, 65))
    cam = bpy.data.objects.new('Studio', bpy.data.cameras.new('Camera'))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.clip_end, cam.data.clip_start = 7000, .486
    return scene


def shader(mat):
    if not mat.node_tree:
        mat.use_nodes = True
    tree = mat.node_tree
    tree.nodes.clear()
    bsdf = tree.nodes.new('ShaderNodeBsdfPrincipled')
    tree.links.new(bsdf.outputs[0], tree.nodes.new('ShaderNodeOutputMaterial').inputs[0])
    return tree, bsdf.inputs


def load_body(key):
    path = DONORS / ('SM_Donor' + key + '.fbx')
    bpy.ops.import_scene.fbx(filepath=str(path), use_anim=False, use_image_search=False)
    meshes = [ob for ob in bpy.context.selected_objects if ob.type == 'MESH']
    assert len(meshes) == 1 and meshes[0].data.uv_layers, path
    body = meshes[0]
    assert 'Donor' in body.data.materials, path
    for mat in body.data.materials:
        tree, inputs = shader(mat)
        if mat.name == 'Liner':
            inputs['Base Color'].default_value = (.012, .014, .018, 1.)
            inputs['Roughness'].default_value = .81
        elif mat.name == 'Glazing':
            inputs['Base Color'].default_value = (.57, .74, .82, 1.)
            inputs['Transmission Weight'].default_value = .91
            inputs['Roughness'].default_value = .064
            inputs['IOR'].default_value = 1.49
        elif mat.name == 'Coach':
            # wheels() binds the shared trim shader from the same Kit format.
            inputs['Roughness'].default_value = .52
        elif mat.name == 'Donor':
            uv = tree.nodes.new('ShaderNodeUVMap')
            uv.uv_map = body.data.uv_layers[0].name
            tex = tree.nodes.new('ShaderNodeTexImage')
            tex.image = bpy.data.images.load(str(DONORS / ('T_Donor' + key + '.png')))
            tree.links.new(uv.outputs[0], tex.inputs['Vector'])
            tree.links.new(tex.outputs['Color'], inputs['Base Color'])
            inputs['Roughness'].default_value = .25
            inputs['Coat Weight'].default_value = .48
            inputs['Coat Roughness'].default_value = .12
            inputs['Metallic'].default_value = .24
        else:
            raise ValueError((path, mat.name))


def part(name):
    kit = Kit(0)
    RECIPES[name][0](kit)
    return kit.build('SM_' + name), kit.sockets


def wheels(scene, key):
    # The chassis owns the axle sockets even when exterior sockets change.
    pins = json.loads((OUT / 'Vehicles' / ('SM_' + key + '.json')).read_text())['sockets']
    wheel, sockets = part(wheel_id(key))
    brake, _ = part('Caliper')
    radius, inset, _ = sockets['BrakeOuter']
    scale = FRAMES[key].tyre / .34
    for j in range(4):
        x, y, z = pins['Axle' + str(j)]
        side = 1 if j % 2 else -1
        for source in (wheel, brake):
            obj = source if not j else source.copy()
            if j:
                scene.collection.objects.link(obj)
            obj.location = (x, -y, z)
            if source == wheel:
                obj.scale = (side * scale, side * scale, scale)
            else:
                obj.location.y -= inset * scale * side
                obj.scale = (scale * radius / 20, side * scale, scale * radius / 20)
                if j >= 2:
                    obj.rotation_euler.y = pi

    mats = set(wheel.data.materials) | set(brake.data.materials)
    for mat in mats:
        tree, inputs = shader(mat)
        tint = tree.nodes.new('ShaderNodeVertexColor')
        tint.layer_name = 'Tint'
        gamma = tree.nodes.new('ShaderNodeGamma')
        gamma.inputs[1].default_value = 2.2
        tree.links.new(tint.outputs[0], gamma.inputs[0])
        if mat.name == 'Rim':
            dark = key in ('M4', 'F812', 'Revuelto', 'STO', 'M750', 'Senna', 'RS6')
            rgb = (54, 57, 64) if dark else (165, 178, 191)
            inputs['Base Color'].default_value = (*[(v / 255.) ** 2.2 for v in rgb], 1.)
        else:
            tree.links.new(gamma.outputs[0], inputs['Base Color'])
        uv = tree.nodes.new('ShaderNodeUVMap')
        uv.uv_map = 'Finish'
        split = tree.nodes.new('ShaderNodeSeparateXYZ')
        tree.links.new(uv.outputs[0], split.inputs[0])
        tree.links.new(split.outputs[0], inputs['Roughness'])
        inverse = tree.nodes.new('ShaderNodeMath')
        inverse.operation = 'SUBTRACT'
        inverse.inputs[0].default_value = 1.
        tree.links.new(split.outputs[1], inverse.inputs[1])
        tree.links.new(inverse.outputs[0], inputs['Metallic'])


def render(scene, path, eye, target, lens, samples, resolution):
    scene.render.resolution_x, scene.render.resolution_y = resolution
    scene.cycles.samples = samples
    scene.camera.data.lens = lens
    scene.camera.location = eye
    point(scene.camera, target)
    scene.render.filepath = str(path)
    bpy.ops.render.render(write_still=True)


def main():
    args = argparse.ArgumentParser(description=__doc__)
    args.add_argument('keys', nargs='*')
    args.add_argument('--review', action='store_true', help='Also render low-cost check views')
    args.add_argument('--skip-existing', action='store_true')
    opt = args.parse_args(sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else [])
    scene = studio()
    if opt.review:
        REVIEW.mkdir(parents=True, exist_ok=True)
    for key in opt.keys or FRAMES:
        frame = FRAMES[key]
        path = DONORS / ('T_Preview' + key + '.png')
        if opt.skip_existing and not opt.review and path.is_file() and path.stat().st_mtime >= max(
                (DONORS / ('SM_Donor' + key + '.fbx')).stat().st_mtime,
                (DONORS / ('SM_Donor' + key + '.json')).stat().st_mtime,
                (DONORS / ('T_Donor' + key + '.png')).stat().st_mtime):
            continue
        load_body(key)
        wheels(scene, key)
        size = frame.half / 2.22
        render(scene, path, V((564, 639, 234)) * size, (0, 0, frame.roof * 49.), 56, 8, (1440, 688))
        if opt.review:
            for label, eye, lens in (('Front', (693, 533, 222), 53),
                                     ('Tail', (-715, 600, 198), 53), ('Side', (0, 965, 108), 62)):
                render(scene, REVIEW / (key + label + '.png'), V(eye) * size,
                       (0, 0, frame.roof * 49.), lens, 3, (800, 432))
        for obj in list(bpy.data.objects):
            if obj.type == 'MESH':
                bpy.data.objects.remove(obj, do_unlink=True)
        # The next tyre may introduce letters from a different tread label.
        typeface.cache_clear()
        bpy.data.orphans_purge(do_recursive=True)
        print('DONOR VIEW', key, 'PASS', flush=True)


if __name__ == '__main__':
    main()
