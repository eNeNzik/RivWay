"""Run with Blender --background --factory-startup --disable-autoexec."""
from pathlib import Path
import sys

import bpy
import bmesh

sys.path.insert(0, str(Path(__file__).resolve().parent / 'scenery'))
sys.path.insert(0, str(Path(__file__).resolve().parent / 'autoshop'))
from kit import Kit, init, fracture_frames
import revuelto


class VehicleKit(Kit):
    def build(self, name):
        obj = super().build(name)
        # Triangulate the generated gauge and hub details before computing
        # MikkTSpace. In particular, don't average across folded returns.
        mesh = obj.data
        bm = bmesh.new()
        bm.from_mesh(mesh)
        bmesh.ops.triangulate(bm, faces=[f for f in bm.faces if len(f.verts)>3])
        bm.to_mesh(mesh)
        bm.free()
        mesh.update()
        self.tangent_angle = 1.18
        fracture_frames(mesh, self.tangent_angle)
        return obj


init()
for key, build in [('RevueltoAM',revuelto.body), ('WheelRevueltoAM',revuelto.wheel)]:
    for lod in range(4):
        m = VehicleKit(lod)
        build(m)
        obj = m.export('Vehicles', key)
        data = obj.data
        bpy.data.objects.remove(obj, do_unlink=True)
        bpy.data.meshes.remove(data)
print('RIVWAY REVUELTO EXPORT PASS')
