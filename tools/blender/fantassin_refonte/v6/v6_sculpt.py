
# ================= v6 : sculpt multiresolution pilote par script (bpy.ops.sculpt.brush_stroke)
import bpy,bmesh,math,os,json,time
import numpy as np
from mathutils import Vector,Matrix,Quaternion
from bpy_extras.view3d_utils import location_3d_to_region_2d
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6"
BR={'Draw':'Draw','Grab':'Grab','Smooth':'Smooth','Crease':'Crease Sharp','CreaseP':'Crease Polish','Blob':'Blob','Pull':'Pull','Fill':'Fill/Deepen','Inflate':'Inflate/Deflate','Clay':'Clay Strips','Flatten':'Flatten/Contrast','Pinch':'Pinch/Magnify','Scrape':'Scrape/Fill','DrawSharp':'Draw Sharp','Elastic':'Elastic Grab'}
VIEWS={'front':(0,-1,0),'back':(0,1,0),'left':(1,0,0),'right':(-1,0,0),'3ql':(0.6,-0.8,0),'3qr':(-0.6,-0.8,0),'low':(0,-0.85,-0.5),'top':(0,-0.5,0.85),'under':(0,-0.3,-0.95)}
LOG=[]
def v3d():
    for w in bpy.context.window_manager.windows:
        for a in w.screen.areas:
            if a.type=='VIEW_3D':
                for r in a.regions:
                    if r.type=='WINDOW': return w,a,r,a.spaces.active.region_3d
def set_view(d,target=(0,-0.08,1.63),dist=0.6):
    w,a,r,rv=v3d(); d=Vector(d).normalized()
    q=(-d).to_track_quat('-Z','Z'); rv.view_perspective='ORTHO'; rv.view_rotation=q; rv.view_location=Vector(target); rv.view_distance=dist; rv.update()
    a.spaces.active.shading.type='SOLID'; a.spaces.active.overlay.show_overlays=False
    return rv
def sculpt_on(name='TETE6',level=None,sym=True):
    o=bpy.data.objects[name]; w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r):
        if bpy.context.object and bpy.context.object.mode!='OBJECT': bpy.ops.object.mode_set(mode='OBJECT')
        for x in bpy.context.view_layer.objects: x.select_set(False)
        o.hide_viewport=False; o.hide_set(False); o.select_set(True); bpy.context.view_layer.objects.active=o
        m=o.modifiers.get('Multires')
        if m and level is not None: m.sculpt_levels=level; m.levels=level
        bpy.ops.object.mode_set(mode='SCULPT')
    o.data.use_mirror_x=sym; ts=bpy.context.scene.tool_settings; ups=ts.unified_paint_settings; ups.use_unified_size=True; ups.use_unified_strength=False; ups.use_locked_size='SCENE'
    return o
def sculpt_off():
    w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r): bpy.ops.object.mode_set(mode='OBJECT')
def brush(kind):
    w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r):
        bpy.ops.brush.asset_activate(asset_library_type='ESSENTIALS',asset_library_identifier='',relative_asset_identifier='brushes\\essentials_brushes-mesh_sculpt.blend\\Brush\\'+BR[kind])
    return bpy.context.scene.tool_settings.sculpt.brush
def stroke(kind,pts,radius,strength=0.5,mode='NORMAL',view='front',sym=None,step=None,auto_smooth=None,note=''):
    """Un trait : pts = points 3D monde (au moins 2), radius en metres. Grab : pts[0] -> pts[-1] dans le plan de la vue."""
    w,a,r,rv=v3d(); d=VIEWS[view] if isinstance(view,str) else view
    P=[Vector(p) for p in pts]; cen=sum(P,Vector())/len(P); set_view(d,target=cen,dist=0.6)
    o=bpy.context.view_layer.objects.active
    if sym is not None: o.data.use_mirror_x=sym
    b=brush(kind); ts=bpy.context.scene.tool_settings; ups=ts.unified_paint_settings; ups.unprojected_radius=radius; b.unprojected_radius=radius; b.strength=strength
    if auto_smooth is not None: b.auto_smooth_factor=auto_smooth
    # echantillonnage du trait
    st=step or radius*0.25; Q=[P[0]]
    for i in range(1,len(P)):
        n=max(1,int(math.ceil((P[i]-P[i-1]).length/st)))
        for k in range(1,n+1): Q.append(P[i-1].lerp(P[i],k/n))
    S=[]
    for i,q in enumerate(Q):
        m=location_3d_to_region_2d(r,rv,q)
        S.append(dict(name='s',location=q[:],mouse=(m.x,m.y),mouse_event=(m.x,m.y),is_start=(i==0),pressure=1.0,size=ups.size,time=float(i)*0.02,x_tilt=0.0,y_tilt=0.0))
    with bpy.context.temp_override(window=w,area=a,region=r):
        res=bpy.ops.sculpt.brush_stroke(stroke=S,mode=mode)
    LOG.append(dict(kind=kind,pts=[tuple(round(c,4) for c in p) for p in P],radius=radius,strength=strength,mode=mode,view=view if isinstance(view,str) else tuple(view),note=note,n=len(S)))
    return res
def coords(name='TETE6'):
    o=bpy.data.objects[name]; dg=bpy.context.evaluated_depsgraph_get(); e=o.evaluated_get(dg); me=e.to_mesh()
    co=np.zeros(len(me.vertices)*3); me.vertices.foreach_get('co',co); e.to_mesh_clear(); return co.reshape(-1,3)
def save_log(name='sculpt_log'):
    p=W6+"\\"+name+".json"; old=json.load(open(p)) if os.path.exists(p) else []
    json.dump(old+LOG,open(p,'w')); n=len(old)+len(LOG); LOG.clear(); return n

# ----------------------------------------------------------------- rendus de comparaison (tete seule contre le gros plan du splash)
def _img_np(path):
    im=bpy.data.images.load(path,check_existing=False); w,h=im.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im); return a.reshape(h,w,4)[::-1]
def _save_np(a,path,q=88):
    a=np.clip(a,0,1); h,w=a.shape[:2]
    if a.shape[2]==3: a=np.dstack([a,np.ones((h,w,1),dtype=np.float32)])
    im=bpy.data.images.new('_tmp',w,h,alpha=False); im.pixels.foreach_set(a[::-1].astype(np.float32).ravel()); im.filepath_raw=path; im.file_format='JPEG' if path.lower().endswith('.jpg') else 'PNG'
    sc=bpy.context.scene; s=sc.render.image_settings; old=(s.file_format,s.quality,s.color_mode); s.file_format=im.file_format; s.quality=q; s.color_mode='RGB'; im.save_render(path,scene=sc); s.file_format,s.quality,s.color_mode=old; bpy.data.images.remove(im)
def _resize(a,w,h):
    H,Wd=a.shape[:2]; yi=np.clip((np.arange(h)+0.5)*H/h,0,H-1).astype(int); xi=np.clip((np.arange(w)+0.5)*Wd/w,0,Wd-1).astype(int); return a[yi][:,xi]
SPLASH_BOX=(420,20,660,260)
def splash_crop(size=600):
    a=_img_np(W6+r"\ref\splash_art_final.png")[...,:3]; x0,y0,x1,y1=SPLASH_BOX; return _resize(a[y0:y1,x0:x1],size,size)
CAMS={'splash':dict(az=10,elev=-14,roll=-8,dist=1.9,lens=185,target=(0.0,-0.08,1.675)),'face':dict(az=0,elev=0,roll=0,dist=2.2,lens=230,target=(0,-0.05,1.665)),
      'profil':dict(az=90,elev=0,roll=0,dist=2.2,lens=230,target=(0,-0.05,1.665)),'34':dict(az=-35,elev=0,roll=0,dist=2.2,lens=230,target=(0,-0.05,1.665))}
def cam_set(az=0,elev=0,roll=0,dist=2,lens=110,target=(0,-0.05,1.66),res=(600,600)):
    sc=bpy.context.scene; cam=bpy.data.objects.get('CAM6')
    if cam is None: cam=bpy.data.objects.new('CAM6',bpy.data.cameras.new('CAM6')); sc.collection.objects.link(cam)
    a=math.radians(az); e=math.radians(elev); t=Vector(target); eye=t+Vector((math.sin(a)*math.cos(e),-math.cos(a)*math.cos(e),math.sin(e)))*dist
    q=(t-eye).to_track_quat('-Z','Y'); q=q@Quaternion((0,0,1),math.radians(roll)); cam.rotation_euler=q.to_euler(); cam.location=eye
    cam.data.lens=lens; cam.data.clip_start=0.05; cam.data.clip_end=30; cam.data.type='PERSP'; sc.camera=cam
    sc.render.resolution_x,sc.render.resolution_y=res; sc.render.resolution_percentage=100; return cam
def rend(name,cam='splash',engine='BLENDER_WORKBENCH',res=(600,600),**kw):
    sc=bpy.context.scene; d=dict(CAMS[cam]); d.update(kw); cam_set(res=res,**d); sc.render.engine=engine; sc.render.image_settings.file_format='PNG'; sc.render.film_transparent=False
    if engine=='BLENDER_WORKBENCH':
        s=sc.display.shading; s.light='STUDIO'; s.color_type='MATERIAL'; s.show_cavity=True; s.cavity_type='BOTH'; s.curvature_ridge_factor=1.2; s.curvature_valley_factor=1.6; s.show_shadows=False; s.show_specular_highlight=True
        sc.display.render_aa='8'
    p=W6+"\\renders\\"+name+".png"; sc.render.filepath=p; bpy.ops.render.render(write_still=True); return p
def planche(name,vis,cams=('splash','face','profil','34'),engine='BLENDER_WORKBENCH',size=600,extra=None):
    """Planche : gros plan du splash, puis la tete sous les cameras demandees. vis = objets visibles."""
    was_sculpt=bpy.context.mode=='SCULPT'
    if was_sculpt: sculpt_off()
    for o in bpy.context.scene.collection.objects:
        if o.type in('MESH','CURVES'): v=o.name in vis; o.hide_viewport=not v; o.hide_render=not v
    T=[splash_crop(size)]
    for c in cams: T.append(_resize(_img_np(rend('_pl_'+c,c,engine,res=(size,size)))[...,:3],size,size))
    if extra: T+= [_resize(_img_np(e)[...,:3],size,size) for e in extra]
    n=len(T); cols=3 if n>3 else n; rows=(n+cols-1)//cols; out=np.zeros((rows*size,cols*size,3),dtype=np.float32)+0.1
    for i,t in enumerate(T): out[(i//cols)*size:(i//cols+1)*size,(i%cols)*size:(i%cols+1)*size]=t
    p=W6+"\\renders\\"+name+".jpg"; _save_np(out,p); return p

def tete_base(levels=2):
    """Repart de CORPS (maillage de base Blender Studio, deja aux proportions) : tete + cou, bouche interne retiree, multires."""
    if bpy.context.mode!='OBJECT': sculpt_off()
    if 'TETE6' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['TETE6'])
    c=bpy.data.objects['CORPS']; fs=np.zeros(len(c.data.polygons),dtype=np.int32); c.data.attributes['.sculpt_face_set'].data.foreach_get('value',fs)
    bm=bmesh.new(); bm.from_mesh(c.data); bm.faces.ensure_lookup_table()
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if f.calc_center_median().z<1.455 or int(fs[f.index]) in (7,8)],context='FACES')
    bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    _clean_fill(bm)
    me=bpy.data.meshes.new('TETE6'); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new('TETE6',me); bpy.context.scene.collection.objects.link(o)
    for p in me.polygons: p.use_smooth=True
    for g in list(o.vertex_groups): o.vertex_groups.remove(g)
    m=bpy.data.materials.get('argile6') or bpy.data.materials.new('argile6'); m.diffuse_color=(0.62,0.50,0.44,1); m.roughness=0.7; me.materials.clear(); me.materials.append(m)
    w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r):
        for x in bpy.context.view_layer.objects: x.select_set(False)
        o.select_set(True); bpy.context.view_layer.objects.active=o; o.modifiers.new('Multires','MULTIRES')
        for i in range(levels): bpy.ops.object.multires_subdivide(modifier='Multires',mode='CATMULL_CLARK')
    return o
def essai(kind,pts,radius,strength,mode='NORMAL',view='front'):
    """Mesure l'effet reel d'un trait (deplacement max, lieu) : sert a etalonner."""
    sculpt_off() if bpy.context.mode=='SCULPT' else None; c0=coords(); sculpt_on('TETE6'); stroke(kind,pts,radius,strength,mode,view); sculpt_off(); c1=coords(); sculpt_on('TETE6')
    d=c1-c0; n=np.linalg.norm(d,axis=1); i=int(n.argmax()); return dict(moved=int((n>1e-5).sum()),max_mm=round(float(n.max())*1000,2),at=tuple(c0[i].round(4)),vec_mm=tuple((d[i]*1000).round(2)))

def _clean_fill(bm):
    # retire les petits morceaux isoles (restes de bouche interne), referme la bouche
    seen=set(); comps=[]
    for v in bm.verts:
        if v in seen: continue
        st=[v]; g=[]
        while st:
            x=st.pop()
            if x in seen: continue
            seen.add(x); g.append(x); st+= [e.other_vert(x) for e in x.link_edges]
        comps.append(g)
    comps.sort(key=len); 
    for g in comps[:-1]: bmesh.ops.delete(bm,geom=g,context='VERTS')
    loops=[e for e in bm.edges if e.is_boundary and all(v.co.z>1.55 for v in e.verts)]
    r=bmesh.ops.holes_fill(bm,edges=loops,sides=0); nf=r['faces']
    if nf: bmesh.ops.triangulate(bm,faces=nf); 
    return len(comps)-1,len(nf)
EYE6=(0.0316,-0.1179,1.6782,0.0124)
def yeux_apercu():
    """Globes d'apercu (sclere, iris, pupille en materiaux simples) pour juger l'ouverture pendant le sculpt."""
    ex,ey,ez,er=EYE6; cols=dict(e6_sclere=(0.80,0.78,0.74,1),e6_iris=(0.10,0.30,0.30,1),e6_pupille=(0.01,0.01,0.01,1),e6_lueur=(0.25,0.95,0.90,1))
    for k,c in cols.items():
        m=bpy.data.materials.get(k) or bpy.data.materials.new(k); m.diffuse_color=c
    for sd,sx in (('L',1),('R',-1)):
        n='OEIL6_'+sd
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
        bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=20,v_segments=14,radius=er*0.985)
        gz=Vector((0.0,-1.0,-0.06)).normalized(); R_=Vector((0,0,1)).rotation_difference(gz).to_matrix(); me=bpy.data.meshes.new(n)
        for v in bm.verts: v.co=R_@v.co+Vector((sx*ex,ey,ez))
        bm.faces.ensure_lookup_table(); idx=[]
        for f in bm.faces:
            a=math.degrees(math.acos(max(-1,min(1,(f.calc_center_median()-Vector((sx*ex,ey,ez))).normalized().dot(gz)))))
            idx.append(2 if a<11 else (1 if a<27 else 0))
        bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(o)
        for k in ('e6_sclere','e6_iris','e6_pupille'): me.materials.append(bpy.data.materials[k])
        if sd=='L': me.materials[1]=bpy.data.materials['e6_lueur']; me.materials[2]=bpy.data.materials['e6_lueur']
        for p,i in zip(me.polygons,idx): p.material_index=i; p.use_smooth=True
VIS6={'TETE6','OEIL6_L','OEIL6_R'}

def serie(nom,traits):
    """Serie de traits : (brosse, points, rayon, force, mode, vue). Journalisee dans sculpt_log.json."""
    sculpt_on('TETE6')
    for tr in traits:
        k,pts,rad,stg=tr[:4]; mode=tr[4] if len(tr)>4 else 'NORMAL'; view=tr[5] if len(tr)>5 else 'front'
        stroke(k,pts,rad,stg,mode,view,note=nom)
    sculpt_off(); return save_log()
def G_(p,d): return [p,(p[0]+d[0],p[1]+d[1],p[2]+d[2])]

from mathutils.bvhtree import BVHTree
BV={}
def bvh_maj(name='TETE6'):
    o=bpy.data.objects[name]; dg=bpy.context.evaluated_depsgraph_get(); BV['t']=BVHTree.FromObject(o,dg); return BV['t']
def cible(p,delta=None):
    """Point de surface le plus proche de p et direction de vue d'ou ce point est le premier touche (perpendiculaire au deplacement pour Grab)."""
    bv=BV['t']; loc,n,i,d=bv.find_nearest(Vector(p)); cands=[]
    if delta is not None and Vector(delta).length>1e-9:
        dl=Vector(delta).normalized(); d0=n-dl*n.dot(dl)
        if d0.length<0.25: d0=dl.orthogonal()
        d0.normalize()
        for a in (0,25,-25,50,-50,75,-75): cands.append(Matrix.Rotation(math.radians(a),3,dl)@d0)
    else:
        cands=[n]+[ (n+Vector(v)*0.6).normalized() for v in ((0,-1,0),(0,0,1),(0,0,-1),(1,0,0),(-1,0,0))]
    best=None
    for c in cands:
        h=bv.ray_cast(loc+c*0.4,-c,1.0); e=(h[0]-loc).length if h[0] is not None else 9
        if best is None or e<best[0]-1e-4: best=(e,c)
        if e<0.0015: break
    return loc,best[1],best[0]
def serie(nom,traits,verbose=True):
    """Serie de traits : (brosse, points, rayon, force, mode[, vue]). Vue automatique : le point vise est verifie visible (lancer de rayon). Grab : points = (depart, deplacement)."""
    if bpy.context.mode=='SCULPT': sculpt_off()
    bvh_maj(); sculpt_on('TETE6'); warn=[]
    for tr in traits:
        k,pts,rad,stg=tr[:4]; mode=tr[4] if len(tr)>4 else 'NORMAL'; view=tr[5] if len(tr)>5 else 'auto'
        if k in('Grab','Elastic'):
            p0,dl=pts; loc,vd,err=cible(p0,dl) if view=='auto' else (Vector(p0),Vector(VIEWS[view]),0); P=[loc,loc+Vector(dl)]
        else:
            Q=[cible(q) for q in pts] if view=='auto' else None
            if Q:
                P=[q[0] for q in Q]; vd=sum((q[1] for q in Q),Vector()).normalized(); err=max((BV['t'].ray_cast(q[0]+vd*0.4,-vd,1.0)[0]-q[0]).length for q in Q)
            else: P=[Vector(q) for q in pts]; vd=Vector(VIEWS[view]); err=0
        if err>0.003: warn.append((k,tuple(round(c,3) for c in P[0]),round(err*1000,1)))
        stroke(k,P,rad,stg,mode,tuple(vd),note=nom)
    sculpt_off(); n=save_log(); return n,warn
def largeurs(zs=(1.56,1.57,1.58,1.59,1.60,1.61,1.62,1.64,1.66)):
    c=coords(); out={}
    for z in zs:
        m=(np.abs(c[:,2]-z)<0.004)&(c[:,1]<-0.02); out[z]=round(float(np.abs(c[m,0]).max())*1000,1) if m.any() else None
    return out
# ZONES6
def _ss(a,b,x):
    t_=np.clip((x-a)/(b-a),0,1); return t_*t_*(3-2*t_)
ZP=dict(machoire=1.0,menton=1.0,joues=0.5,pommettes=1.0,arcades=1.5,yeux=1.0,bouche=1.0,
        jaw=[(1.553,0.017),(1.565,0.033),(1.58,0.048),(1.60,0.061),(1.62,0.069),(1.64,None)],
        oeil=dict(xi=0.0195,xo=0.0458,zi=1.6755,zo=1.6808,up=0.0035,lo=0.0023,pk=0.50,R=0.0130,cy=-0.1172))
def z_machoire(P,k):
    P=P.copy(); x,y,z=P[:,0],P[:,1],P[:,2]; ax=np.abs(x); zj=1.556+(np.clip(y,-0.125,-0.02)+0.12)*(0.050/0.09)     # bord inferieur de la machoire (menton -> angle)
    face=(z>zj-0.002)&(y<-0.02); zs=np.array([a_ for a_,b_ in ZP['jaw']]); w0=[]
    for a_ in zs:
        m=face&(np.abs(z-a_)<0.006); w0.append(float(ax[m].max()) if m.any() else 0.05)
    w0=np.array(w0); w1=np.array([b_ if b_ is not None else w0[i] for i,(a_,b_) in enumerate(ZP['jaw'])]); s=np.interp(z,zs,w1/w0,left=w1[0]/w0[0],right=1.0); W0=np.interp(z,zs,w0)
    wy=_ss(-0.02,-0.045,y)*_ss(zj-0.014,zj+0.002,z)*_ss(1.645,1.625,z); f=1+(s-1)*np.clip(ax/W0,0,1.1)*wy*k; P[:,0]=x*f; return P
def z_menton(P,k):
    P=P.copy(); x,y,z=P[:,0],P[:,1],P[:,2]; w=np.exp(-((z-1.558)/0.020)**2)*_ss(-0.07,-0.11,y)*np.exp(-(x/0.04)**2)*k; P[:,2]=z-0.004*w; P[:,1]=y-0.0045*w; return P
def _bump(P,c,sig,d,k):
    P=P.copy(); sx=np.sign(P[:,0]); c=np.array(c); q=P.copy(); q[:,0]=np.abs(q[:,0]); w=np.exp(-(((q-c)/np.array(sig))**2).sum(1))*k; P[:,0]+=sx*d[0]*w; P[:,1]+=d[1]*w; P[:,2]+=d[2]*w; return P
def z_joues(P,k): return _bump(P,(0.056,-0.082,1.620),(0.016,0.022,0.020),(-0.0030,0.0030,0.0),k)
def z_pommettes(P,k): 
    P=_bump(P,(0.064,-0.085,1.656),(0.016,0.022,0.011),(0.0030,-0.0022,0.0),k); return _bump(P,(0.046,-0.118,1.650),(0.012,0.012,0.009),(0.0008,-0.0018,0.0),k)
def z_arcades(P,k):
    P=P.copy(); x,y,z=P[:,0],P[:,1],P[:,2]; ax=np.abs(x); zb=1.698+0.003*_ss(0.01,0.05,ax); w=np.exp(-((z-zb)/0.0065)**2)*_ss(0.070,0.050,ax)*_ss(-0.095,-0.115,y)*k
    P[:,1]=y-0.0040*w; P[:,2]=z-0.0038*w*_ss(0.046,0.010,ax)-0.0008*w; return P
def z_bouche(P,k):
    P=_bump(P,(0.0,-0.147,1.607),(0.030,0.03,0.022),(0,0.0030,0),k); P=_bump(P,(0.0,-0.150,1.603),(0.024,0.014,0.0085),(0,0.0034,0),k); P=_bump(P,(0.017,-0.142,1.645),(0.008,0.012,0.009),(-0.0022,0.0008,0),k); x,y,z=P[:,0],P[:,1],P[:,2]; zm=1.6035
    w=_ss(0.034,0.022,np.abs(x))*_ss(-0.118,-0.130,y)*_ss(0.016,0.008,np.abs(z-zm))*k; P[:,2]=zm+(z-zm)*(1-0.28*w)
    wc=np.exp(-((np.abs(x)-0.024)/0.007)**2)*np.exp(-((z-zm)/0.006)**2)*_ss(-0.11,-0.125,y)*k; P[:,2]-=0.0016*wc; return P
def fente_actuelle(me,sx):
    """Fente visible des paupieres du maillage de base, par lancer de rayons de face : haut et bas par colonne."""
    bm=bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table(); fl=bm.faces.layers.int.get('.sculpt_face_set'); bv=BVHTree.FromBMesh(bm)
    ex,ey,ez,er=EYE6; xs=np.arange(0.012,0.054,0.001); top=np.full(len(xs),np.nan); bot=np.full(len(xs),np.nan)
    for i,x in enumerate(xs):
        zz=[]
        for z in np.arange(ez-0.014,ez+0.014,0.0002):
            h=bv.ray_cast(Vector((sx*x,-0.4,z)),Vector((0,1,0)),1.0)
            if h[0] is not None and bm.faces[h[2]][fl] in (2,3): zz.append(z)
        if zz: top[i]=max(zz); bot[i]=min(zz)
    bm.free(); return xs,top,bot
def z_yeux(P,k,me):
    """Paupieres : la fente visible (mesuree par rayons) est remise en amande (coins, sommet), la peau suit le globe."""
    P=P.copy(); E=ZP['oeil']; ex,ey,ez,er=EYE6; R=E['R']; rep={}
    for sx in (1,-1):
        xs,top,bot=fente_actuelle(me,sx); ok=~np.isnan(top); rep[sx]=(round(float(xs[ok].min()),4),round(float(xs[ok].max()),4),round(float(np.nanmax(top-bot))*1000,1))
        x0,x1=xs[ok].min(),xs[ok].max(); mid0=np.where(ok,(top+bot)/2,np.nan); zc_in=np.interp(xs,xs[ok],mid0[ok]); top=np.where(ok,top,zc_in); bot=np.where(ok,bot,zc_in)
        Q=P.copy(); Q[:,0]*=sx; reg=np.where((Q[:,0]>0.006)&(Q[:,0]<0.064)&(Q[:,1]<E['cy']+0.004)&(np.abs(Q[:,2]-ez)<0.030))[0]
        x,y,z=Q[reg,0],Q[reg,1],Q[reg,2]; zt=np.interp(x,xs,top); zb=np.interp(x,xs,bot)
        # ancienne abscisse -> nouvelle (coins deplaces), puis amande
        xn=np.interp(x,[0.006,x0,x1,0.064],[0.006,E['xi'],E['xo'],0.064]); s=np.clip((xn-E['xi'])/(E['xo']-E['xi']),0,1); zc=E['zi']+(E['zo']-E['zi'])*s
        sh=np.where(s<E['pk'],np.sin(0.5*np.pi*s/E['pk']),np.sin(0.5*np.pi*(1-s)/(1-E['pk'])))**0.75
        zU=zc+E['up']*sh; zL=zc-E['lo']*np.sin(np.pi*s)**0.8; H=0.017; H2=0.015
        zn=np.where(z>=zt,zU+(z-zt)*np.clip((zt+H-zU)/H,0.2,None),np.where(z<=zb,zL-(zb-z)*np.clip((zL-(zb-H2))/H2,0.2,None),zL+(z-zb)/np.maximum(zt-zb,1e-5)*(zU-zL)))
        zn=np.where(z>zt+H,z,np.where(z<zb-H2,z,zn))
        def ys(xx,zz):
            r2=R*R-(xx-ex)**2-(zz-ez)**2; return E['cy']-np.sqrt(np.maximum(r2,0.0)), r2>0
        y0,in0=ys(x,z); y1,in1=ys(xn,zn); yn=y+np.where(in0&in1,y1-y0,0.0)
        N=np.c_[xn,yn,zn]; O=np.c_[x,y,z]; N=O+(N-O)*k; N[:,0]*=sx; P[reg]=N
        # la peau reste hors du globe
        Q=P.copy(); Q[:,0]*=sx; v=Q-np.array([ex,E['cy'],ez]); dist=np.linalg.norm(v,axis=1); ins=(dist<R+0.0003)&(Q[:,1]<E['cy']+0.003)
        Q[ins]=np.array([ex,E['cy'],ez])+v[ins]/dist[ins][:,None]*(R+0.0003); Q[:,0]*=sx; P[ins]=Q[ins]
    ZP['_fente']=rep; return P
def tete_zones(levels=3,only=None):
    """Formes primaires par zones (cles de forme sur le maillage de base, reglables), puis multires pour le sculpt a la brosse."""
    o=tete_base(0); me=o.data; o.modifiers.remove(o.modifiers['Multires'])
    fs=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['.sculpt_face_set'].data.foreach_get('value',fs); loop=set()
    bm=bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table()
    for e in bm.edges:
        s_={int(fs[f.index]) for f in e.link_faces}
        if (2 in s_ or 3 in s_) and len(s_)>1: loop.update(v.index for v in e.verts)
    bm.free(); loop=sorted(loop)
    P=np.zeros(len(me.vertices)*3); me.vertices.foreach_get('co',P); P=P.reshape(-1,3); o.shape_key_add(name='Basis'); rep={}
    for nm,fn in (('yeux',z_yeux),('machoire',z_machoire),('menton',z_menton),('joues',z_joues),('pommettes',z_pommettes),('arcades',z_arcades),('bouche',z_bouche)):
        if only and nm not in only: continue
        Q=fn(P,ZP[nm],me) if nm=='yeux' else fn(P,ZP[nm]); kb=o.shape_key_add(name=nm); kb.data.foreach_set('co',Q.ravel()); kb.value=1.0
        # chaque cle est relative a l'etat precedent : on empile
        rep[nm]=round(float(np.linalg.norm(Q-P,axis=1).max())*1000,2); P=Q
    # fige le melange, garde une copie a cles pour retouche
    if 'TETE6_ZONES' in bpy.data.meshes: bpy.data.meshes.remove(bpy.data.meshes['TETE6_ZONES'])
    keep=me.copy(); keep.name='TETE6_ZONES'; keep.use_fake_user=True
    o.shape_key_clear(); me.vertices.foreach_set('co',P.ravel()); me.update()
    # ouvre les yeux : retire le bouchon de l'orbite, donne une epaisseur au bord des paupieres
    bm=bmesh.new(); bm.from_mesh(me); bm.faces.ensure_lookup_table(); fl=bm.faces.layers.int.get('.sculpt_face_set')
    bmesh.ops.delete(bm,geom=[f for f in bm.faces if f[fl] in (2,3)],context='FACES'); bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
    bm.normal_update(); bm.to_mesh(me); bm.free(); me.update()
    for p_ in me.polygons: p_.use_smooth=True
    w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r):
        for x in bpy.context.view_layer.objects: x.select_set(False)
        o.select_set(True); bpy.context.view_layer.objects.active=o; o.modifiers.new('Multires','MULTIRES')
        for i in range(levels): bpy.ops.object.multires_subdivide(modifier='Multires',mode='CATMULL_CLARK')
    o.modifiers['Multires'].levels=min(2,levels); return rep,len(loop)
def yeux_apercu():
    ex,ey,ez,er=EYE6; E=ZP['oeil']; cols=dict(e6_sclere=(0.80,0.78,0.74,1),e6_iris=(0.10,0.30,0.30,1),e6_pupille=(0.01,0.01,0.01,1),e6_lueur=(0.25,0.95,0.90,1))
    for k,c in cols.items():
        m=bpy.data.materials.get(k) or bpy.data.materials.new(k); m.diffuse_color=c
    for sd,sx in (('L',1),('R',-1)):
        n='OEIL6_'+sd
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
        bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=20,v_segments=14,radius=E['R'])
        gz=Vector((0.0,-1.0,-0.04)).normalized(); R_=Vector((0,0,1)).rotation_difference(gz).to_matrix(); me=bpy.data.meshes.new(n); cen=Vector((sx*ex,E['cy'],ez))
        cen2=cen+Vector((sx*0.0008,0,0))
        for v in bm.verts: v.co=R_@v.co+cen
        bm.faces.ensure_lookup_table(); idx=[]
        for f in bm.faces:
            a=math.degrees(math.acos(max(-1,min(1,(f.calc_center_median()-cen).normalized().dot(gz))))); idx.append(2 if a<9 else (1 if a<24 else 0))
        bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(n,me); bpy.context.scene.collection.objects.link(o)
        for k in ('e6_sclere','e6_iris','e6_pupille'): me.materials.append(bpy.data.materials[k])
        if sd=='L': me.materials[1]=bpy.data.materials['e6_lueur']; me.materials[2]=bpy.data.materials['e6_lueur']
        for p_,i in zip(me.polygons,idx): p_.material_index=i; p_.use_smooth=True
# SERIES6
B1=[
 ('Draw',[(0.008,-0.150,1.698),(0.030,-0.144,1.701),(0.054,-0.124,1.702)],0.007,0.06),
 ('Draw',[(0.016,-0.139,1.6905),(0.032,-0.136,1.6925),(0.049,-0.126,1.6915)],0.006,0.04,'INVERT','front'),
 ('Draw',[(0.0,-0.150,1.699),(0.0,-0.149,1.704)],0.006,0.03,'INVERT'),
 ('Draw',[(0.0,-0.147,1.690),(0.0,-0.158,1.656)],0.006,0.04),
 ('Flatten',[(0.011,-0.145,1.674),(0.013,-0.146,1.652)],0.008,0.5),
 ('Crease',[(0.0185,-0.140,1.650),(0.0165,-0.146,1.641)],0.004,0.15),
 ('Draw',[(0.019,-0.142,1.640),(0.027,-0.136,1.622),(0.031,-0.128,1.606)],0.007,0.014,'INVERT'),
 ('Crease',[(0.0,-0.146,1.6035),(0.012,-0.143,1.6035),(0.019,-0.137,1.6025)],0.0035,0.14),
 ('Smooth',[(0.022,-0.133,1.603),(0.034,-0.120,1.601)],0.008,0.6),
 ('Draw',[(0.0,-0.146,1.5965),(0.013,-0.142,1.5975)],0.006,0.010),
 ('Smooth',[(0.0,-0.150,1.609),(0.016,-0.144,1.607)],0.007,0.5),
 ('Draw',[(0.0,-0.152,1.628),(0.0,-0.151,1.615)],0.004,0.02,'INVERT'),
 ('Draw',[(0.0,-0.134,1.585),(0.012,-0.131,1.586)],0.008,0.018,'INVERT'),
 ('Flatten',[(0.062,-0.068,1.636),(0.048,-0.100,1.597)],0.016,0.5),
 ('Draw',[(0.069,-0.058,1.643),(0.058,-0.092,1.638),(0.046,-0.114,1.635)],0.010,0.03,'INVERT'),
 ('Draw',[(0.065,-0.030,1.609),(0.046,-0.080,1.582),(0.022,-0.114,1.563)],0.008,0.04),
 ('Draw',[(0.020,-0.132,1.668),(0.044,-0.118,1.667)],0.007,0.03,'INVERT'),
 ('Draw',[(0.058,0.000,1.600),(0.040,-0.035,1.540),(0.020,-0.060,1.480)],0.012,0.05),
 ('Draw',[(0.0,-0.083,1.518),(0.0,-0.082,1.510)],0.010,0.05),
]
# FISSURES6
FISS=[ # eclairs principaux du cote consume (x>0) : points de passage, largeur relative
 ('joue',[(0.037,-0.126,1.6715),(0.041,-0.120,1.655),(0.038,-0.121,1.638),(0.043,-0.112,1.620),(0.037,-0.113,1.600),(0.041,-0.100,1.584),(0.034,-0.092,1.566),(0.036,-0.070,1.545),(0.026,-0.070,1.520),(0.031,-0.064,1.495),(0.022,-0.062,1.470)],1.0),
 ('oreille',[(0.038,-0.121,1.638),(0.050,-0.105,1.632),(0.060,-0.083,1.638),(0.070,-0.055,1.630)],0.6),
 ('front',[(0.010,-0.128,1.742),(0.017,-0.136,1.726),(0.013,-0.142,1.712),(0.022,-0.143,1.701)],0.7),
 ('tempe',[(0.068,-0.070,1.712),(0.058,-0.098,1.697),(0.050,-0.113,1.689)],0.5),
 ('machoire',[(0.041,-0.100,1.584),(0.052,-0.075,1.580),(0.060,-0.045,1.590)],0.5),
 ('cou',[(0.036,-0.070,1.545),(0.050,-0.045,1.530),(0.055,-0.025,1.505),(0.066,-0.015,1.480)],0.6),
 ('sourcil',[(0.050,-0.113,1.689),(0.047,-0.118,1.680)],0.4),
 ('nez',[(0.022,-0.143,1.701),(0.018,-0.140,1.690),(0.0125,-0.146,1.678)],0.4),
]
def fissures(seed=3,pas=0.004,amp=0.0022):
    """Polylignes denses, en zigzag, posees sur la surface : memes traces pour le sculpt (Crease) et pour la peinture (lueur)."""
    rs=np.random.RandomState(seed); bvh_maj(); bv=BV['t']; out=[]
    for nm,pts,wd in FISS:
        P=[Vector(p_) for p_ in pts]; Q=[P[0]]
        for a,b in zip(P[:-1],P[1:]):
            n=max(1,int((b-a).length/pas)); d=(b-a).normalized(); s1=d.cross(Vector((0,0,1))); s1=s1.normalized() if s1.length>0.1 else Vector((1,0,0)); s2=d.cross(s1)
            for k in range(1,n+1):
                q=a.lerp(b,k/n)
                if k<n: q=q+s1*rs.uniform(-amp,amp)+s2*rs.uniform(-amp,amp)
                Q.append(q)
        out.append((nm,[tuple(bv.find_nearest(q)[0]) for q in Q],wd))
    json.dump(out,open(W6+r"\fissures.json",'w')); return out
def serie_fissures(force=0.32,rayon=0.0028):
    F=fissures(); T=[]
    for nm,pts,wd in F: T.append(('Crease',pts,rayon*(0.7+0.3*wd),force*(0.6+0.4*wd)))
    o=bpy.data.objects['TETE6']
    if bpy.context.mode=='SCULPT': sculpt_off()
    bvh_maj(); sculpt_on('TETE6',sym=False); warn=[]
    for k,pts,rad,stg in T:
        # par morceaux de 4 points, vue le long de la normale moyenne
        for i in range(0,len(pts)-1,3):
            seg=pts[i:i+4]
            if len(seg)<2: continue
            Q=[cible(q) for q in seg]; vd=sum((q[1] for q in Q),Vector()).normalized(); stroke(k,[q[0] for q in Q],rad,stg,'NORMAL',tuple(vd),sym=False,note='fissures')
    sculpt_off(); o.data.use_mirror_x=True; return save_log(),len(F)
