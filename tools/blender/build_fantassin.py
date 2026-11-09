import bpy, sys, math
from mathutils import Vector
M='/mnt/user-data/uploads/best-slayer/assets/models/characters/source/mixamo/'
OUT=sys.argv[1]
IMPACT={}
ANIMS=['idle','run','attack_1','attack_2','attack_3','throw','dash','jump','hit','death']
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.fbx(filepath=M+'fantassin_rig.fbx')
arm=[o for o in bpy.data.objects if o.type=='ARMATURE'][0]; arm.name='Fantassin_Rig'
body=[o for o in bpy.data.objects if o.type=='MESH'][0]
for a in list(bpy.data.actions): bpy.data.actions.remove(a)
# --- animations ---
for name in ANIMS:
    before=set(bpy.data.objects); acts_before=set(bpy.data.actions)
    bpy.ops.import_scene.fbx(filepath=M+name+'.fbx')
    new=[a for a in bpy.data.actions if a not in acts_before]
    act=max(new, key=lambda a:a.frame_range[1]-a.frame_range[0])
    act.name=name; act.use_fake_user=True
    for a in new:
        if a is not act: bpy.data.actions.remove(a)
    for o in set(bpy.data.objects)-before: bpy.data.objects.remove(o, do_unlink=True)
    arm.animation_data_create(); arm.animation_data.action=act
    sc=bpy.context.scene; f0,f1=int(act.frame_range[0]),int(act.frame_range[1])
    pb=arm.pose.bones['mixamorig:Hips']; inv=arm.matrix_world.inverted().to_3x3()
    sc.frame_set(f0); h0=(arm.matrix_world@pb.head).copy()
    hand=[]
    for f in range(f0,f1+1):
        sc.frame_set(f)
        h=arm.matrix_world@pb.head
        d=Vector((h0.x-h.x, h0.y-h.y, 0.0))
        if d.length>1e-5:
            m=pb.matrix.copy(); m.translation=m.translation+inv@d; pb.matrix=m
            bpy.context.view_layer.update()
            pb.keyframe_insert('location', frame=f)
        hand.append((arm.matrix_world@arm.pose.bones['mixamorig:RightHand'].head).copy())
    sp=[(hand[i+1]-hand[i]).length for i in range(len(hand)-1)]
    imp=sp.index(max(sp))+1 if sp else 0
    IMPACT[name]=round(imp/max(1,(f1-f0)),3)
    print('ANIM',name,act.frame_range[:],'impact',IMPACT[name])
# --- poids : épaulière et attaches rattachées au buste, cape détachée du bras ---
vg={g.name:g for g in body.vertex_groups}
def setw(v, weights):
    for g in v.groups[:]:
        body.vertex_groups[g.group].remove([v.index])
    for n,w in weights.items(): vg[n].add([v.index], w, 'REPLACE')
ARM_CHAIN=('LeftArm','LeftForeArm','LeftHand','RightArm','RightForeArm','RightHand')
stats={'pad':0,'strap':0,'cape':0}
for v in body.data.vertices:
    c=v.co  # coordonnées locales == monde (vérifié : même boîte englobante)
    c=body.matrix_world@v.co
    d=math.hypot(c.y-0.04, c.z-1.40)
    if 0.17 < c.x < 0.5 and 1.28 < c.z < 1.68 and d > 0.085:
        setw(v,{'mixamorig:Spine2':0.6,'mixamorig:LeftShoulder':0.4}); stats['pad']+=1; continue
    if c.y > 0.13 and abs(c.x) < 0.3 and c.z > 1.15:
        setw(v,{'mixamorig:Spine2':1.0}); stats['strap']+=1; continue
    if c.z < 1.30 and abs(c.x) < 0.45:
        gs=[(body.vertex_groups[g.group].name,g.weight) for g in v.groups]
        if any(n.split(':')[-1] in ARM_CHAIN for n,_ in gs):
            keep={n:w for n,w in gs if n.split(':')[-1] not in ARM_CHAIN and w>0}
            s=sum(keep.values())
            setw(v,{k:w/s for k,w in keep.items()} if s>0 else {'mixamorig:Spine1':1.0}); stats['cape']+=1
print('REWEIGHT',stats)
# --- lames accrochées au haut du dos ---
arm.data.pose_position='REST'; bpy.context.view_layer.update()
before=set(bpy.data.objects)
bpy.ops.import_scene.gltf(filepath='/tmp/fant/out4/chr_fantassin_lames.glb')
for o in set(bpy.data.objects)-before:
    if o.type=='MESH':
        mw=o.matrix_world.copy()
        o.parent=arm; o.parent_type='BONE'; o.parent_bone='mixamorig:Spine2'
        o.matrix_world=mw; o.name='Lames'
arm.data.pose_position='POSE'
# --- épée (procédurale) dans la main droite ---
import bmesh
def box(bm, x0,x1,y0,y1,z0,z1, mat):
    vs=[bm.verts.new(v) for v in [(x0,y0,z0),(x1,y0,z0),(x1,y1,z0),(x0,y1,z0),(x0,y0,z1),(x1,y0,z1),(x1,y1,z1),(x0,y1,z1)]]
    for f in [(0,1,2,3),(4,7,6,5),(0,4,5,1),(1,5,6,2),(2,6,7,3),(3,7,4,0)]:
        bm.faces.new([vs[i] for i in f]).material_index=mat
def mat(name,col,metal,rough,emit=None):
    m=bpy.data.materials.new(name); m.use_nodes=True; b=m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value=(*col,1); b.inputs['Metallic'].default_value=metal; b.inputs['Roughness'].default_value=rough
    if emit: b.inputs['Emission Color'].default_value=(*emit,1); b.inputs['Emission Strength'].default_value=3.0
    return m
me=bpy.data.meshes.new('Epee'); bm=bmesh.new()
# lame : base 0.12 de large, pointe biseautée, épaisseur 0.03 ; axe +Z
L=1.0; W=0.065; T=0.016
base=[(-W,-T,0.08),(W,-T,0.08),(W,T,0.08),(-W,T,0.08)]
mid=[(-W,-T,0.08+L*0.82),(W,-T,0.08+L*0.82),(W,T,0.08+L*0.82),(-W,T,0.08+L*0.82)]
tip=(W*0.6,0,0.08+L)
vb=[bm.verts.new(v) for v in base]; vm=[bm.verts.new(v) for v in mid]; vt=bm.verts.new(tip)
for i in range(4): bm.faces.new([vb[i],vb[(i+1)%4],vm[(i+1)%4],vm[i]]).material_index=0
bm.faces.new(vb[::-1]).material_index=0
for i in range(4): bm.faces.new([vm[i],vm[(i+1)%4],vt]).material_index=0
box(bm,-0.012,0.012,-T-0.004,T+0.004,0.12,0.08+L*0.78,1)        # fissure turquoise
box(bm,-0.16,0.16,-0.035,0.035,0.045,0.085,2)                    # garde
box(bm,-0.022,0.022,-0.022,0.022,-0.20,0.045,3)                  # poignée
box(bm,-0.035,0.035,-0.035,0.035,-0.25,-0.20,2)                  # pommeau
bm.to_mesh(me); bm.free()
for m in [mat('Lame',(0.42,0.44,0.46),0.8,0.35), mat('Fissure',(0.1,0.9,0.8),0.0,0.4,(0.15,1.0,0.85)), mat('Laiton',(0.55,0.4,0.2),0.9,0.45), mat('Cuir',(0.12,0.09,0.08),0.0,0.8)]:
    me.materials.append(m)
sword=bpy.data.objects.new('Epee',me); bpy.context.scene.collection.objects.link(sword)
arm.data.pose_position='REST'; bpy.context.view_layer.update()
hb=arm.pose.bones['mixamorig:RightHand']
hm=arm.matrix_world@hb.matrix
fingers=(hm.to_3x3()@Vector((0,1,0))).normalized()
grip=hm.translation + fingers*0.075 + Vector((0,0,-0.02))
from mathutils import Matrix
zdir=Vector((0,-1,0)); xdir=fingers.cross(zdir).normalized() if False else Vector((0,0,1)).cross(zdir).normalized()
ydir=zdir.cross(xdir)
R=Matrix((xdir,ydir,zdir)).transposed().to_4x4(); R.translation=grip
sword.matrix_world=R
bpy.context.view_layer.update()
mw=sword.matrix_world.copy()
sword.parent=arm; sword.parent_type='BONE'; sword.parent_bone='mixamorig:RightHand'; sword.matrix_world=mw
arm.data.pose_position='POSE'
print('IMPACT', IMPACT)
# --- export ---
arm.animation_data_create(); arm.animation_data.action=bpy.data.actions['idle']
bpy.ops.object.select_all(action='SELECT')
bpy.ops.export_scene.gltf(filepath=OUT, export_format='GLB', export_animation_mode='ACTIONS', export_force_sampling=True, export_apply=False)
print('EXPORTED')
