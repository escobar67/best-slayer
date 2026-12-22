import bpy,sys,os,math
glb,normal,rm,out,use=sys.argv[sys.argv.index('--')+1:]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=glb)
for a in [o for o in bpy.data.objects if o.type=='ARMATURE']: a.data.pose_position='REST'
obj=next(o for o in bpy.data.objects if o.type=='MESH' and o.active_material)
mat=obj.active_material; t=mat.node_tree; b=next(n for n in t.nodes if n.type=='BSDF_PRINCIPLED')
if use=='1':
    im=t.nodes.new('ShaderNodeTexImage'); im.image=bpy.data.images.load(normal); im.image.colorspace_settings.name='Non-Color'
    nm=t.nodes.new('ShaderNodeNormalMap'); t.links.new(im.outputs['Color'],nm.inputs['Color']); t.links.new(nm.outputs['Normal'],b.inputs['Normal'])
    r=t.nodes.new('ShaderNodeTexImage'); r.image=bpy.data.images.load(rm); r.image.colorspace_settings.name='Non-Color'
    sep=t.nodes.new('ShaderNodeSeparateColor'); t.links.new(r.outputs['Color'],sep.inputs['Color']); t.links.new(sep.outputs['Green'],b.inputs['Roughness'])
sc=bpy.context.scene; sc.render.engine='CYCLES'; sc.cycles.samples=48; sc.render.resolution_x=900; sc.render.resolution_y=900
sc.world=bpy.data.worlds.new('w'); sc.world.color=(0.18,0.18,0.19)
mn=[min(v[i] for v in [obj.matrix_world@vv.co for vv in obj.data.vertices]) for i in range(3)]
mx=[max(v[i] for v in [obj.matrix_world@vv.co for vv in obj.data.vertices]) for i in range(3)]
c=[(a+bb)/2 for a,bb in zip(mn,mx)]; h=mx[2]-mn[2]
cam=bpy.data.objects.new('c',bpy.data.cameras.new('c')); sc.collection.objects.link(cam); sc.camera=cam
cam.data.lens=60
d=h*2.2; cam.location=(c[0]+d*0.6,c[1]-d*0.8,c[2]+h*0.25)
dirv=[c[i]-cam.location[i] for i in range(3)]
import mathutils; cam.rotation_euler=mathutils.Vector(dirv).to_track_quat('-Z','Y').to_euler()
for loc,en,col in [((c[0]+3,c[1]-1,c[2]+1.2),600,(1,0.75,0.5)),((c[0]-3,c[1]+2,c[2]+2),300,(0.5,0.65,1))]:
    L=bpy.data.objects.new('l',bpy.data.lights.new('l','AREA')); L.data.energy=en; L.data.color=col; L.data.size=0.5; L.location=loc; sc.collection.objects.link(L)
    L.rotation_euler=mathutils.Vector([c[i]-loc[i] for i in range(3)]).to_track_quat('-Z','Y').to_euler()
sc.render.filepath=out; bpy.ops.render.render(write_still=True)
