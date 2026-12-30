"""Reopen the cut FBX in Blender, locate the attachments and measure scuff panels.

Run after cut_fleet.py and before import_donors.py. The complete roster
also writes Saved/Scenery/DonorPanels.inl. The physics chassis, wheel and
cockpit sockets remain the ones in the assembled RivWay bodies.
"""
from pathlib import Path
import json
import sys
import bpy
import numpy as np
from mathutils.bvhtree import BVHTree
sys.path.insert(0,str(Path(__file__).resolve().parent))
from fleet import FRAMES
from kit import init,ROOT,OUT,V


def measure(name):
    spec=FRAMES[name]
    file=OUT/'Donors'/('SM_Donor'+name+'.fbx')
    meta=file.with_suffix('.json')
    info=json.loads(meta.read_text())
    bpy.ops.import_scene.fbx(filepath=str(file),use_anim=False)
    ob,=[o for o in bpy.context.selected_objects if o.type=='MESH']
    mesh=ob.data
    mesh.calc_loop_triangles()
    assert info['tris']==len(mesh.loop_triangles)
    assert len(mesh.uv_layers) and ob.material_slots[0].name=='Donor'
    # FBX in cm with the Blender Y reflection undone.
    pts=np.array([tuple(ob.matrix_world@v.co) for v in mesh.vertices])*[1,-1,1]
    for k,op in [('low',np.min),('high',np.max)]:
        assert np.max(abs(np.array(info[k])*100-op(pts,axis=0)))<.015,(name,k)
    faces=[tuple(t.vertices) for t in mesh.loop_triangles if t.material_index==0]
    tree=BVHTree.FromPolygons(pts.tolist(),faces,all_triangles=True)
    L,W,H=np.array((spec.half,spec.width,spec.roof))*100
    # The colour of the source GLB can differ from the saved RivWay
    # paint index. Sample exposed door panels in linear RGB so that the
    # old painted-on windows can be replaced with matching pillar paint.
    centres=pts[np.asarray(faces)].mean(axis=1)
    flank=(abs(centres[:,0])<L*.28)&(centres[:,2]>H*.36)&(centres[:,2]<H*.57)
    if name=='Revuelto':
        # Most triangles at the rear of the door belong to the black intake.
        flank&=centres[:,0]>.05*L
    # Some supercars tuck in sharply behind the front arches.
    shoulder=np.quantile(abs(centres[flank,1]),.95)
    on_door=flank&(abs(centres[:,1])>shoulder*.87)
    uv=np.asarray([tuple(corner.uv) for corner in mesh.uv_layers[0].data])
    corners=np.asarray([tuple(t.loops) for t in mesh.loop_triangles if t.material_index==0])
    samples=uv[corners[on_door]].mean(axis=1)
    base=bpy.data.images.load(str(file.with_name('T_Donor'+name+'.png')),check_existing=False)
    assert base.colorspace_settings.name=='sRGB' and len(samples)>12,(name,len(samples))
    width,height=base.size
    pixels=np.empty(width*height*4,dtype=np.float32)
    base.pixels.foreach_get(pixels)
    sx,sy=(samples*[width-1,height-1]).round().astype(int).T
    colours=pixels.reshape(height,width,4)[sy,sx,:3]
    # Blender's byte-backed Image exposes the original encoded channels.
    linear=np.where(colours<.04045,colours/12.92,((colours+.055)/1.055)**2.4)
    info['factory_colour']=np.median(linear,axis=0).astype(float).round(6).tolist()
    bpy.data.images.remove(base)
    sockets={}
    def cast(direction,point):
        start=V(point)+V(direction)*400
        return tree.ray_cast(start,-V(direction),400)[0]
    def end(k,y,z):
        hit=cast((k,0,0),(0,y,z))
        return hit.x*k if hit else 0.
    def pin(label,x,y,z):
        sockets[label]=[round(float(v),4) for v in (x,y,z)]
    # The roof (not the top of a wing) carries the patrol lamp. The
    # mounting feet straddle the central ridge.
    xroof=max(range(-45,35,5),key=lambda x:cast((0,0,1),(x,0,0)).z)
    zroof=np.mean([cast((0,0,1),(xroof,y,0)).z for y in (-21,21)])
    pin('Beacon',xroof,0,zroof-.4)
    # Find the nearest flat mounting patch, avoiding the slope of the rear
    # glass, raised grille and exhaust. Leave room for the plate backing.
    def plate(z):
        samples=np.array([end(-1,y,z+dz) for y in (-23,-11,0,11,23) for dz in (-5,0,5)])
        return np.ptp(samples)+.36*abs(z-H*.373)+.13*(L-max(samples)),max(samples)
    zp=min(range(int(H*.284),int(H*.51)),key=lambda z:plate(z)[0])
    pin('Plate',-plate(zp)[1]-2.6,0,zp)
    for k,side in [(-1,'L'),(1,'R')]:
        outlet=k*.48*W
        z=spec.tyre*83.
        pin('Exhaust'+side,-max(.94*L,end(-1,outlet,z))-.7,outlet,z)
    # Fit the three wear patches separately on the left and right.
    # Avoid averaging small asymmetries out of the original bodywork.
    def sample(panel,side):
        w=.84*W if panel else 0.
        target=H*(.34 if panel==1 else .387)
        def at(z,t):
            if panel:
                return end(1 if panel==1 else -1,side*w*(.53+.19*t),z)
            hit=cast((0,side,0),(22.3+18.8*t,0,z))
            return side*hit.y if hit else 0.
        def score(z):
            line=np.array([at(z,t) for t in np.linspace(-1,1,7)])
            return .16*abs(z-target)+np.max(abs(np.diff(line,2)))+.1*((L if panel else W)-line.min())
        z=min(range(int(target-9),int(target+10)),key=score)
        values=[at(z,t) for t in (-1,0,1)]+[w,z,(at(z+2,0)-at(z-2,0))*.25]
        assert min(values[:3])>.54*(L if panel else W),(name,panel,side,values)
        return '{'+','.join(f'{v:.3f}' for v in values)+'}'
    patches=['{'+','.join(sample(p,k) for k in (-1,1))+'}' for p in range(3)]
    info['sockets']=sockets
    meta.write_text(json.dumps(info,indent=2))
    print(name,len(faces),'paint triangles',sockets['Plate'],sockets['Beacon'],flush=True)
    bpy.data.objects.remove(ob,do_unlink=True)
    bpy.data.meshes.remove(mesh)
    for mat in list(bpy.data.materials):
        if not mat.users:
            bpy.data.materials.remove(mat)
    return '    {'+', '.join(patches)+'}, // '+name+'\n'


if __name__=='__main__':
    init()
    args=sys.argv[sys.argv.index('--')+1:] if '--' in sys.argv else []
    targets=[k for k in args if k!='verify'] or list(FRAMES)
    rows='// Generated by Tools/measure_donors.py. Door, nose and tail for each side in cm.\n'
    rows+=''.join(measure(key) for key in targets)
    if targets==list(FRAMES):
        (OUT/'DonorPanels.inl').write_text(rows,encoding='utf-8')
        if 'verify' in args:
            assert rows==(ROOT/'Source/RivWay/DonorPanels.inl').read_text(encoding='utf-8')
    print('RIVWAY DONOR MEASURE PASS',len(targets))
