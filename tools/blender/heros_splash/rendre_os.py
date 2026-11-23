"""Contrôle de près d'une partie du corps : six vues orthographiques à échelle fixe (barre de 10 cm), centrées sur les sommets
liés à un os, dans une pose du jeu. Sert à juger une main, un pied, une tête sans se fier à une vue d'ensemble.

    python3 rendre_os.py <héros.glb> <sortie.png> <idle:0.4 | rest> <mixamorig:LeftHand> [champ en m, 0.42]

Variables : RES (taille d'une vue), SPP (échantillons), HIDE=cape,pierre (matériaux à masquer)."""
import bpy, sys, os, numpy as np
from mathutils import Vector
glb,out,pose,bone=sys.argv[1:5]; champ=float(sys.argv[5]) if len(sys.argv)>5 else 0.42; RES=int(os.environ.get("RES","520"))
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
bpy.ops.import_scene.gltf(filepath=glb)
for o in list(bpy.data.objects):
    if o.name.startswith("Icosphere"): bpy.data.objects.remove(o, do_unlink=True)
arm=next(o for o in bpy.data.objects if o.type=='ARMATURE'); sc=bpy.context.scene
if pose=="rest": arm.data.pose_position='REST'
else:
    nm,fr=pose.split(":"); act=bpy.data.actions[nm]
    for t in arm.animation_data.nla_tracks: t.mute=True
    arm.animation_data.action=act
    try: arm.animation_data.action_slot=act.slots[0]
    except Exception: pass
    f0,f1=act.frame_range; sc.frame_set(int(f0+(f1-f0)*float(fr)))
if os.environ.get("HIDE"):
    import bmesh
    for o in bpy.data.objects:
        if o.type!='MESH': continue
        idx=[i for i,m in enumerate(o.data.materials) if m and any(m.name.startswith(h) for h in os.environ["HIDE"].split(","))]
        if idx: bm=bmesh.new(); bm.from_mesh(o.data); bmesh.ops.delete(bm, geom=[f for f in bm.faces if f.material_index in idx], context='FACES'); bm.to_mesh(o.data); bm.free()
bpy.context.view_layer.update(); dg=bpy.context.evaluated_depsgraph_get(); P=[]
for o in bpy.data.objects:
    if o.type!='MESH' or bone not in o.vertex_groups: continue
    gi=o.vertex_groups[bone].index; ev=o.evaluated_get(dg); me=ev.to_mesh()
    for v in o.data.vertices:
        if any(g.group==gi and g.weight>0.9 for g in v.groups): P.append((ev.matrix_world@me.vertices[v.index].co)[:])
    ev.to_mesh_clear()
P=np.array(P); c=Vector(P.mean(0)); print("os",bone,len(P),"sommets ; étendue posée",np.ptp(P,0).round(3))
pb=arm.pose.bones[bone]; M=arm.matrix_world@pb.matrix; ax=[M.col[i].xyz.normalized() for i in range(3)]      # x, y (le long de la main), z de l'os
sc.render.engine='CYCLES'; sc.cycles.samples=int(os.environ.get("SPP","16")); sc.cycles.use_denoising=True; sc.cycles.device='CPU'
try: sc.view_settings.view_transform='Standard'
except Exception: pass
w=bpy.data.worlds.new("w"); sc.world=w; w.use_nodes=True; bg=w.node_tree.nodes["Background"]; bg.inputs[0].default_value=(0.32,0.32,0.34,1); bg.inputs[1].default_value=1.2
for nm,rot,e in (("key",(0.9,0,0.6),3.0),("fill",(1.1,0,-2.2),1.5),("back",(1.0,0,3.1),1.5)):
    l=bpy.data.objects.new(nm,bpy.data.lights.new(nm,'SUN')); l.data.energy=e; l.rotation_euler=rot; sc.collection.objects.link(l)
cam=bpy.data.objects.new("cam",bpy.data.cameras.new("cam")); sc.collection.objects.link(cam); sc.camera=cam; cam.data.type='ORTHO'; cam.data.ortho_scale=champ
vues=[("dos de la main",ax[2]),("paume",-ax[2]),("tranche A",ax[0]),("tranche B",-ax[0]),("bout des doigts",ax[1]),("face monde",Vector((0,-1,0.15)).normalized())]
tiles=[]
for i,(nom,d) in enumerate(vues):
    cam.location=c+d*3; cam.rotation_euler=(c-cam.location).to_track_quat('-Z','Y').to_euler(); cam.data.clip_start=0.5 if not os.environ.get("COUPE") else 3-float(os.environ["COUPE"]); cam.data.clip_end=20
    sc.render.resolution_x=RES; sc.render.resolution_y=RES; sc.render.filepath=out+".%d.png"%i; bpy.ops.render.render(write_still=True); tiles.append((nom,sc.render.filepath))
from PIL import Image, ImageDraw
S=Image.new("RGB",(RES*len(tiles),RES)); d=ImageDraw.Draw(S)
for k,(nom,t) in enumerate(tiles):
    S.paste(Image.open(t).convert("RGB"),(k*RES,0)); d.text((k*RES+6,4),nom,fill=(255,255,255)); os.remove(t)
px=RES/champ; d.line((10,RES-14,10+0.10*px,RES-14),fill=(255,255,0),width=3); d.text((14+0.10*px,RES-22),"10 cm",fill=(255,255,0))
S.save(out); print("ok",out)
