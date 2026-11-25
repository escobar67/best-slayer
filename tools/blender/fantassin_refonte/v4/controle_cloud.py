# Controle independant du GLB livre, Blender sans interface (module bpy) : python3 controle_cloud.py chr_fantassin_v4.glb
import bpy, bmesh, sys, json
bpy.ops.wm.read_factory_settings(use_empty=True); bpy.ops.import_scene.gltf(filepath=sys.argv[-1])
out={}
for o in bpy.data.objects:
    if o.type=='ARMATURE':
        nb=[b.name for b in o.data.bones]; out['squelette']=dict(nom=o.name,os=len(nb),mixamo=sum(n.startswith('mixamorig') for n in nb),autres=[n for n in nb if not n.startswith('mixamorig')])
    if o.type!='MESH': continue
    me=o.data; bm=bmesh.new(); bm.from_mesh(me); bmesh.ops.remove_doubles(bm,verts=bm.verts,dist=1e-6); bm.normal_update()
    r=dict(parent=o.parent.name if o.parent else None,os_parent=o.parent_bone,tris=sum(len(p.vertices)-2 for p in me.polygons),
           non_manifold=sum(1 for e in bm.edges if len(e.link_faces)>2),bords=sum(1 for e in bm.edges if e.is_boundary),
           degenerees=sum(1 for f in bm.faces if f.calc_area()<1e-10),sens_incoherent=sum(1 for e in bm.edges if len(e.link_faces)==2 and not e.is_contiguous),
           materiaux=[m.name for m in me.materials],uv=len(me.uv_layers))
    bm.free()
    if o.vertex_groups:
        c=[len([g for g in v.groups if g.weight>1e-5]) for v in me.vertices]; s=[sum(g.weight for g in v.groups) for v in me.vertices]
        r.update(influences_max=max(c),sans_poids=sum(1 for x in c if x==0),somme_poids=(round(min(s),3),round(max(s),3)))
    out[o.name]=r
out['images']=[(i.name,i.size[0],i.size[1]) for i in bpy.data.images if i.size[0]]
print('CONTROLE '+json.dumps(out,ensure_ascii=False))
