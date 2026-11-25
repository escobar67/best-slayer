
# ================= v6 : tete bas-poly, UV continue (sans miroir), cuisson haut-poly -> bas-poly
import bpy,bmesh,math,os,json,time,traceback
import numpy as np
from mathutils import Vector,Matrix
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6"
RES6=2048
def _act(o):
    for x in bpy.context.view_layer.objects: x.select_set(False)
    o.hide_viewport=False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active=o
def bg(name,fn,*a,**k):
    p=W6+"\\bg_%s.json"%name
    if os.path.exists(p): os.remove(p)
    def run():
        t=time.time()
        try: r=fn(*a,**k); d=dict(ok=True,res=repr(r)[:3000],s=round(time.time()-t,1))
        except Exception: d=dict(ok=False,err=traceback.format_exc()[-3000:],s=round(time.time()-t,1))
        json.dump(d,open(p,'w')); return None
    bpy.app.timers.register(run,first_interval=0.2); return p
def bg_res(name):
    p=W6+"\\bg_%s.json"%name; return json.load(open(p)) if os.path.exists(p) else None
def tete_hi():
    if 'TETE6_HI' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['TETE6_HI'])
    s=bpy.data.objects['TETE6']; s.modifiers['Multires'].levels=s.modifiers['Multires'].total_levels
    dg=bpy.context.evaluated_depsgraph_get(); me=bpy.data.meshes.new_from_object(s.evaluated_get(dg)); me.name='TETE6_HI'
    o=bpy.data.objects.new('TETE6_HI',me); bpy.context.scene.collection.objects.link(o)
    for p in me.polygons: p.use_smooth=True
    return len(me.polygons)
def tete_lo(r_arriere=0.30,r_oreille=0.45):
    """Bas-poly : cage du multires recalee sur le sculpt (apply base), visage garde entier, arriere/oreilles/cou decimes (symetrie conservee)."""
    for n in ('TETE6_LO',):
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
    s=bpy.data.objects['TETE6']; o=s.copy(); o.data=s.data.copy(); o.name='TETE6_LO'; o.data.name='TETE6_LO'; bpy.context.scene.collection.objects.link(o); _act(o)
    bpy.ops.object.multires_base_apply(modifier='Multires'); o.modifiers.remove(o.modifiers['Multires'])
    me=o.data
    # symetrise la cage (les fissures du cote consume ne doivent pas tordre la cage) : non, on garde la forme, on decime seulement
    def dec(sel,ratio):
        g=o.vertex_groups.new(name='_d'); idx=[v.index for v in me.vertices if sel(v.co)]
        if not idx: o.vertex_groups.remove(g); return 0
        si=set(idx); fr=sum(1 for p in me.polygons if all(v in si for v in p.vertices))/len(me.polygons); ratio=1-(1-ratio)*fr
        g.add(idx,1.0,'REPLACE'); m=o.modifiers.new('dec','DECIMATE'); m.ratio=ratio; m.vertex_group='_d'; m.use_symmetry=True; m.symmetry_axis='X'; m.use_collapse_triangulate=False
        _act(o); bpy.ops.object.modifier_apply(modifier='dec'); o.vertex_groups.remove(o.vertex_groups['_d']); return len(idx)
    ear=lambda c: abs(c.x)>0.070 and -0.06<c.y<0.0 and 1.62<c.z<1.70
    a=dec(lambda c:(c.y>-0.02 or c.z>1.752) and c.z>1.60 and not ear(c),r_arriere)
    a+=dec(lambda c:c.z<1.535 or (c.y>-0.03 and c.z<=1.60),0.5)
    b=dec(ear,r_oreille)
    for p in me.polygons: p.use_smooth=True
    return dict(arriere=a,oreilles=b,sommets=len(me.vertices),tris=sum(len(p.vertices)-2 for p in me.polygons))
def tete_uv():
    """Depliage en un seul ilot (couture a l'arriere du crane, cachee par les cheveux) : pas de couture de miroir sur le visage."""
    o=bpy.data.objects['TETE6_LO']; me=o.data; _act(o); bm=bmesh.new(); bm.from_mesh(me); n=0
    import heapq
    for e in bm.edges: e.seam=False
    bm.verts.ensure_lookup_table(); bnd=[v for v in bm.verts if v.is_boundary and v.co.z<1.50 and v.co.y>0.0]
    src=min(bnd,key=lambda v:abs(v.co.x)); dst=min(bm.verts,key=lambda v:(v.co-Vector((0,-0.085,1.776))).length)
    D={src.index:0.0}; prev={}; H=[(0.0,src.index)]
    while H:
        d,i=heapq.heappop(H)
        if i==dst.index: break
        if d>D.get(i,1e9): continue
        v=bm.verts[i]
        for e in v.link_edges:
            w=e.other_vert(v); mx=abs((v.co.x+w.co.x)/2); c=e.calc_length()*(1+(mx/0.003)**2); nd=d+c
            if nd<D.get(w.index,1e9): D[w.index]=nd; prev[w.index]=(i,e); heapq.heappush(H,(nd,w.index))
    i=dst.index
    while i in prev:
        j,e=prev[i]; e.seam=True; n+=1; i=j
    bm.to_mesh(me); bm.free()
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    try: bpy.ops.uv.unwrap(method='MINIMUM_STRETCH',iterations=40,margin=0.01)
    except Exception: bpy.ops.uv.unwrap(method='ANGLE_BASED',margin=0.01)
    bpy.ops.uv.pack_islands(margin=0.01); bpy.ops.object.mode_set(mode='OBJECT')
    uv=np.zeros(len(me.loops)*2); me.uv_layers[0].data.foreach_get('uv',uv); uv=uv.reshape(-1,2)
    # ilot dans [0.01,0.99]x[0.13,0.99] ; la bande du bas est reservee aux yeux
    mn,mx=uv.min(0),uv.max(0); sc=min(0.98/(mx[0]-mn[0]),0.86/(mx[1]-mn[1])); uv=(uv-mn)*sc+np.array([0.01,0.13]); me.uv_layers[0].data.foreach_set('uv',uv.ravel()); me.update()
    # etirement : rapport d'aire UV / aire 3D par face
    A3=np.array([p.area for p in me.polygons]); AU=[]
    for p in me.polygons:
        q=uv[list(p.loop_indices)]; AU.append(0.5*abs(sum(q[i][0]*q[(i+1)%len(q)][1]-q[(i+1)%len(q)][0]*q[i][1] for i in range(len(q)))))
    AU=np.array(AU); r=AU/np.maximum(A3,1e-12); r/=np.median(r)
    cen=np.array([p.center[:] for p in me.polygons]); face=(cen[:,1]<-0.06)
    return dict(coutures=n,couverture=round(float(AU.sum()),3),etirement_p5_p95=(round(float(np.percentile(r,5)),2),round(float(np.percentile(r,95)),2)),visage_p5_p95=(round(float(np.percentile(r[face],5)),2),round(float(np.percentile(r[face],95)),2)),texel_mm_visage=round(float(np.sqrt(np.median(A3[face]/AU[face]))/RES6*1000),3))
# CUISSON6
POS_C=(0.0,-0.04,1.61); POS_S=2.5     # position codee : (P-C)*S+0.5
def _img(name,res=None,fl=True):
    res=res or RES6; im=bpy.data.images.get(name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(name,res,res,alpha=False,float_buffer=fl); im.colorspace_settings.name='Non-Color'; return im
def _mat_lo(im):
    m=bpy.data.materials.get('t6_bake_lo') or bpy.data.materials.new('t6_bake_lo'); m.use_nodes=True; nt=m.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfDiffuse'); nt.links.new(b.outputs[0],out.inputs[0]); tn=nt.nodes.new('ShaderNodeTexImage'); tn.image=im; nt.nodes.active=tn; tn.select=True; return m
def _mat_hi(kind):
    m=bpy.data.materials.get('t6_bake_hi') or bpy.data.materials.new('t6_bake_hi'); m.use_nodes=True; nt=m.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); g=nt.nodes.new('ShaderNodeNewGeometry')
    if kind=='pos':
        e=nt.nodes.new('ShaderNodeEmission'); s=nt.nodes.new('ShaderNodeVectorMath'); s.operation='SUBTRACT'; s.inputs[1].default_value=POS_C; nt.links.new(g.outputs['Position'],s.inputs[0])
        k=nt.nodes.new('ShaderNodeVectorMath'); k.operation='MULTIPLY_ADD'; k.inputs[1].default_value=(POS_S,)*3; k.inputs[2].default_value=(0.5,0.5,0.5); nt.links.new(s.outputs[0],k.inputs[0]); nt.links.new(k.outputs[0],e.inputs[0]); nt.links.new(e.outputs[0],out.inputs[0])
    elif kind=='curv':
        e=nt.nodes.new('ShaderNodeEmission'); nt.links.new(g.outputs['Pointiness'],e.inputs[0]); nt.links.new(e.outputs[0],out.inputs[0])
    else:
        b=nt.nodes.new('ShaderNodeBsdfDiffuse'); nt.links.new(b.outputs[0],out.inputs[0])
    return m
def cuire(kinds=('ntan','nobj','pos','curv','ao'),ext=0.004,ao_samples=48):
    """Cuisson haut-poly (TETE6_HI) -> bas-poly (TETE6_LO) : normale tangente, normale objet, position, courbure, occlusion. Resultats en .npy dans bakes/."""
    sc=bpy.context.scene; lo=bpy.data.objects['TETE6_LO']; hi=bpy.data.objects['TETE6_HI']; eng=sc.render.engine; sc.render.engine='CYCLES'
    try: sc.cycles.device='GPU'
    except Exception: pass
    for o in sc.collection.objects:
        if o.type=='MESH': o.hide_render=o.name not in('TETE6_LO','TETE6_HI'); 
    hi.hide_viewport=False; lo.hide_viewport=False; out={}; os.makedirs(W6+r"\bakes",exist_ok=True)
    for kd in kinds:
        im=_img('t6_'+kd); lo.data.materials.clear(); lo.data.materials.append(_mat_lo(im)); hi.data.materials.clear(); hi.data.materials.append(_mat_hi(kd))
        for x in bpy.context.view_layer.objects: x.select_set(False)
        hi.select_set(True); lo.select_set(True); bpy.context.view_layer.objects.active=lo; sc.cycles.samples=ao_samples if kd=='ao' else 4
        sc.render.bake.use_selected_to_active=True; sc.render.bake.cage_extrusion=ext; sc.render.bake.max_ray_distance=ext*2.5; sc.render.bake.margin=0; sc.render.bake.use_clear=True
        t0=time.time()
        if kd=='ntan': bpy.ops.object.bake(type='NORMAL',normal_space='TANGENT')
        elif kd=='nobj': bpy.ops.object.bake(type='NORMAL',normal_space='OBJECT')
        elif kd=='ao': bpy.ops.object.bake(type='AO')
        else: bpy.ops.object.bake(type='EMIT')
        a=np.zeros(RES6*RES6*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(RES6,RES6,4); np.save(W6+"\\bakes\\t6_%s.npy"%kd,a[...,:3].astype(np.float16) if kd!='pos' else a[...,:3]); out[kd]=round(time.time()-t0,1)
    sc.render.engine=eng; return out
# FIN6
OE=dict(R=0.0130,cy=-0.1172,ex=0.0316,ez=1.6782); EYE_UV=dict(L=(0.070,0.065),R=(0.200,0.065),r=0.055); GAZE=dict(L=(0.0,-1.0,-0.05),R=(0.0,-1.0,-0.05))
def tete_fin(mat):
    """Tete finale : bas-poly + deux calottes d'oeil (UV dans la bande reservee), un seul materiau."""
    for n in ('TETE6_FIN',):
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
    lo=bpy.data.objects['TETE6_LO']; bm=bmesh.new(); bm.from_mesh(lo.data); uvl=bm.loops.layers.uv.verify(); n0=len(bm.faces); ne=0
    for sd,sx in (('L',1),('R',-1)):
        e=bmesh.new(); bmesh.ops.create_uvsphere(e,u_segments=14,v_segments=10,radius=OE['R']); gz=Vector(GAZE[sd]).normalized(); R_=Vector((0,0,1)).rotation_difference(gz).to_matrix(); cen=Vector((sx*OE['ex'],OE['cy'],OE['ez']))
        bmesh.ops.delete(e,geom=[f for f in e.faces if f.calc_center_median().z<-OE['R']*0.05],context='FACES'); bmesh.ops.delete(e,geom=[v for v in e.verts if not v.link_faces],context='VERTS')
        vm={}
        for v in e.verts: vm[v]=bm.verts.new(R_@v.co+cen)
        cu,cv=EYE_UV[sd]; r=EYE_UV['r']
        for f in e.faces:
            nf=bm.faces.new([vm[v] for v in f.verts]); nf.smooth=True; ne+=len(f.verts)-2
            for l,v in zip(nf.loops,f.verts): l[uvl].uv=(cu-sx*0+ v.co.x/OE['R']*r, cv+v.co.y/OE['R']*r)
        e.free()
    me=bpy.data.meshes.new('TETE6_FIN'); bm.normal_update(); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new('TETE6_FIN',me); bpy.context.scene.collection.objects.link(o)
    me.materials.clear(); me.materials.append(mat)
    for p in me.polygons: p.use_smooth=True
    return dict(tris=sum(len(p.vertices)-2 for p in me.polygons),tris_yeux=ne,sommets=len(me.vertices))
def studio_tete():
    sc=bpy.context.scene; w=bpy.data.worlds.get('W6') or bpy.data.worlds.new('W6'); sc.world=w; w.use_nodes=True; nt=w.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputWorld'); mix=nt.nodes.new('ShaderNodeMixShader'); lp=nt.nodes.new('ShaderNodeLightPath'); b1=nt.nodes.new('ShaderNodeBackground'); b2=nt.nodes.new('ShaderNodeBackground')
    b1.inputs[0].default_value=(0.20,0.21,0.25,1); b1.inputs[1].default_value=0.55; b2.inputs[0].default_value=(0.014,0.014,0.018,1); b2.inputs[1].default_value=1.0
    nt.links.new(lp.outputs['Is Camera Ray'],mix.inputs[0]); nt.links.new(b1.outputs[0],mix.inputs[1]); nt.links.new(b2.outputs[0],mix.inputs[2]); nt.links.new(mix.outputs[0],out.inputs[0])
    def light(name,loc,energy,color,size,target=(0,-0.06,1.64)):
        o=bpy.data.objects.get(name)
        if o is None: o=bpy.data.objects.new(name,bpy.data.lights.new(name,'AREA')); sc.collection.objects.link(o)
        o.location=loc; o.data.energy=energy; o.data.color=color; o.data.size=size; o.rotation_euler=(Vector(target)-Vector(loc)).to_track_quat('-Z','Y').to_euler(); o.hide_render=False; o.hide_viewport=False; return o
    light('T6_key',(-0.75,-1.25,2.35),62,(1.0,0.95,0.90),0.7); light('T6_fill',(0.9,-1.1,1.45),14,(0.75,0.88,1.0),1.0)
    light('T6_rim',(0.9,0.85,2.0),14,(0.55,0.95,1.0),0.5); light('T6_rim2',(-0.95,0.8,1.9),12,(0.70,0.85,1.0),0.5)
    for o in sc.collection.objects:
        if o.type=='LIGHT' and not o.name.startswith('T6_'): o.hide_render=True; o.hide_viewport=True
    sc.view_settings.view_transform='Standard'; sc.view_settings.look='None'
    try: sc.eevee.taa_render_samples=32
    except Exception: pass
# CONTROLES6
def controle(name):
    o=bpy.data.objects[name]; me=o.data; bm=bmesh.new(); bm.from_mesh(me); bm.normal_update()
    nm=sum(1 for e in bm.edges if len(e.link_faces)>2); bd=sum(1 for e in bm.edges if e.is_boundary); deg=sum(1 for f in bm.faces if f.calc_area()<1e-10); iso=sum(1 for v in bm.verts if not v.link_faces)
    inc=sum(1 for e in bm.edges if len(e.link_faces)==2 and not e.is_contiguous)
    co=np.array([v.co[:] for v in bm.verts]); key=np.round(co/1e-5).astype(np.int64); dbl=len(co)-len(np.unique(key,axis=0))
    uvl=bm.loops.layers.uv.active; uv=np.array([l[uvl].uv[:] for f in bm.faces for l in f.loops]) if uvl else np.zeros((1,2))
    coutures_visage=sum(1 for e in bm.edges if e.seam and max(v.co.y for v in e.verts)<-0.02)
    r=dict(tris=sum(len(f.verts)-2 for f in bm.faces),sommets=len(bm.verts),non_manifold=nm,bords=bd,degenerees=deg,isoles=iso,doubles=dbl,aretes_sens_incoherent=inc,uv_hors_01=int(((uv<0)|(uv>1)).any(1).sum()),coutures_uv_sur_le_visage=coutures_visage)
    bm.free(); return r
def tuiles(nom='t6_final',size=900):
    S={}; q=W6+r"\scripts\v6_sculpt.py"; exec(compile(open(q,encoding='utf-8').read(),q,'exec'),S); studio_tete()
    for o in bpy.context.scene.collection.objects:
        if o.type in('MESH','CURVES'): v=o.name in('TETE6_FIN','Cheveux6'); o.hide_viewport=not v; o.hide_render=not v
    V=[('splash',{}),('face',{}),('34',{}),('34',dict(az=35)),('profil',{}),('profil',dict(az=180))]; T=[]
    for i,(c,kw) in enumerate(V): T.append(S['_resize'](S['_img_np'](S['rend']('_t%d'%i,c,'BLENDER_EEVEE_NEXT',res=(size,size),**kw))[...,:3],size,size))
    out=np.zeros((2*size,3*size,3),dtype=np.float32)
    for i,t_ in enumerate(T): out[(i//3)*size:(i//3+1)*size,(i%3)*size:(i%3+1)*size]=t_
    p=W6+"\\renders\\"+nom+".jpg"; S['_save_np'](out,p,q=93); return p
