# ================================================================= v4 : epauliere en dalles et cape en bandes rigides, modelees dans la pose de la planche
def skin_mats():
    r=rig(); W_=r.matrix_world; Wi=W_.inverted()
    return {pb.name: W_@pb.matrix@pb.bone.matrix_local.inverted()@Wi for pb in r.pose.bones}
def blend_mat(weights,SM=None):
    SM=SM or skin_mats(); M=Matrix(((0,0,0,0),)*4)
    for n,w in weights.items(): M=M+SM[n]*w
    return M
def dalle(name,pts,thick,out,bev=0.004,seed=0,notch=True,back_bev=0.0):
    """Dalle anguleuse : contour 3D a peu pres plan, epaisseur du cote 'out', biseau sur la face visible, eclats sur les longues aretes."""
    import random; random.seed(seed)
    P=[Vector(p) for p in pts]; c=sum(P,Vector())/len(P); n=Vector((0,0,0))
    for a,b in zip(P,P[1:]+P[:1]): n+=(a-c).cross(b-c)
    n.normalize()
    if n.dot(Vector(out))<0: P=P[::-1]; n=-n
    if notch:
        Q=[]
        for a,b in zip(P,P[1:]+P[:1]):
            Q.append(a); L=(b-a).length
            if L>0.075:
                t=random.uniform(0.3,0.7); m=a.lerp(b,t); e=(b-a).normalized(); inw=n.cross(e)
                d=random.uniform(0.004,0.008); w=random.uniform(0.006,0.013)
                Q+= [m-e*w, m+inw*d+e*random.uniform(-0.004,0.004), m+e*w*random.uniform(0.6,1.2)]
        P=Q
    N=len(P)
    def inset(P,d):
        o=[]
        for i in range(N):
            a,b,c_=P[i-1],P[i],P[(i+1)%N]; e1=(b-a).normalized(); e2=(c_-b).normalized(); n1=n.cross(e1); n2=n.cross(e2)
            bis=n1+n2; bis=bis.normalized() if bis.length>1e-6 else n1
            o.append(b+bis*d/max(0.45,bis.dot(n1)))
        return o
    bm=bmesh.new()
    B=[bm.verts.new(p) for p in P]; M_=[bm.verts.new(p+n*(thick-bev)) for p in P]; T=[bm.verts.new(p+n*thick) for p in inset(P,bev)]
    for i in range(N):
        j=(i+1)%N; bm.faces.new((B[i],B[j],M_[j],M_[i])); bm.faces.new((M_[i],M_[j],T[j],T[i]))
    ft=bm.faces.new(T); fb=bm.faces.new(B[::-1])
    bmesh.ops.triangulate(bm,faces=[ft,fb],quad_method='BEAUTY',ngon_method='BEAUTY')
    bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
    o=new_obj(name); bm.to_mesh(o.data); bm.free(); o['n']=n[:]; return o
def poser_dalle(o,bv,clear=0.006,step=0.003,maxit=40):
    """Decale la dalle (rigide) le long de sa normale jusqu'a degager le corps pose."""
    n=Vector(o['n']); k=0
    for _ in range(maxit):
        worst=1e9
        for v in o.data.vertices:
            pt,nr,fi,d=bv.find_nearest(v.co)
            if pt is None: continue
            sd=(v.co-pt).dot(nr); worst=min(worst,sd)
        if worst>=clear: break
        o.data.transform(Matrix.Translation(n*step)); k+=1
    return k
def finir_piece(o,weights,vary=None,sub=0):
    """Poids (rigides ou par sommet), retour a la pose de liaison, UV, aretes vives, attribut 'piece'."""
    me=o.data; SM=skin_mats()
    if vary is None:
        me.transform(blend_mat(weights,SM).inverted()); set_weights(o,weights)
    else:
        o.vertex_groups.clear(); G={}
        for v in me.vertices:
            w=vary(v.co); M=blend_mat(w,SM); v.co=M.inverted()@v.co
            for k,x in w.items():
                if x>1e-4: G.setdefault(k,o.vertex_groups.new(name=k) if k not in o.vertex_groups else o.vertex_groups[k]).add([v.index],x,'REPLACE')
    me.update()
    while me.uv_layers: me.uv_layers.remove(me.uv_layers[0])
    me.uv_layers.new(name='UVMap'); act(o); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(50),island_margin=0.02); bpy.ops.object.mode_set(mode='OBJECT')
    m=mat_of(o.name); mat=bpy.data.materials.get('fv2_'+m) or bpy.data.materials.new('fv2_'+m); me.materials.clear(); me.materials.append(mat)
    for p_ in me.polygons: p_.use_smooth=True
    bm=bmesh.new(); bm.from_mesh(me)
    for e in bm.edges:
        e.smooth=not (len(e.link_faces)==2 and e.calc_face_angle(0)>math.radians(32))
    bm.to_mesh(me); bm.free()
    if 'piece' in me.attributes: me.attributes.remove(me.attributes['piece'])
    me.attributes.new('piece','INT','FACE').data.foreach_set('value',[MATS.index(m)]*len(me.polygons))
    if 'pos0' in me.attributes: me.attributes.remove(me.attributes['pos0'])
    me.attributes.new('pos0','FLOAT_VECTOR','POINT').data.foreach_set('vector',np.array([c_ for v in me.vertices for c_ in v.co],dtype=np.float32))
    if 'sub' in me.attributes: me.attributes.remove(me.attributes['sub'])
    me.attributes.new('sub','INT','FACE').data.foreach_set('value',[sub]*len(me.polygons))
# --- contours (x,z) releves sur la planche (face: axe 444 px, dos: axe 1231 px, 423 px/m) ; y = plan incline
ARM_SLOPE=0.405     # le bras gauche de la planche part vers l'arriere : dy/dx
def _pl(y0,z0,y1,z1,kx=0.0,x0=0.0):
    return lambda x,z: y0+(y1-y0)*(z-z0)/(z1-z0)+kx*(x-x0)
DALLES=[
 # nom, contour (x,z), plan y(x,z), epaisseur, poids, graine
 ('DALLE_F1',[(0.012,1.455),(0.05,1.478),(0.105,1.515),(0.10,1.46),(0.082,1.405),(0.03,1.412)],_pl(-0.135,1.405,-0.095,1.515),0.016,{'epauliere':1.0},11),
 ('DALLE_F2',[(0.10,1.555),(0.15,1.585),(0.25,1.535),(0.21,1.498),(0.14,1.458),(0.105,1.385),(0.075,1.40)],_pl(-0.150,1.39,-0.012,1.585),0.022,{'epauliere':0.8,'mixamorig:LeftArm':0.2},12),
 ('DALLE_F3',[(0.25,1.515),(0.265,1.528),(0.395,1.47),(0.36,1.435),(0.30,1.44),(0.235,1.447),(0.212,1.495)],_pl(-0.062,1.435,0.035,1.528,ARM_SLOPE,0.30),0.020,{'mixamorig:LeftArm':1.0},13),
 ('DALLE_F4',[(0.14,1.457),(0.21,1.497),(0.236,1.446),(0.25,1.41),(0.16,1.36),(0.086,1.386)],_pl(-0.132,1.36,-0.118,1.497,0.14,0.10),0.018,{'epauliere':0.8,'mixamorig:LeftArm':0.2},14),
 ('DALLE_F5',[(0.25,1.412),(0.33,1.43),(0.322,1.365),(0.30,1.33),(0.19,1.295),(0.155,1.345)],_pl(-0.100,1.295,-0.092,1.43,0.33,0.20),0.018,{'epauliere':0.5,'mixamorig:LeftArm':0.5},15),
 ('DALLE_B1',[(0.285,1.525),(0.165,1.59),(0.12,1.555),(0.085,1.515),(0.03,1.47),(0.04,1.44),(0.10,1.40),(0.19,1.44),(0.27,1.50)],_pl(0.148,1.40,0.022,1.59),0.022,{'epauliere':0.8,'mixamorig:LeftArm':0.2},16),
 ('DALLE_B2',[(0.42,1.465),(0.30,1.52),(0.27,1.50),(0.26,1.44),(0.35,1.42),(0.40,1.425)],_pl(0.172,1.42,0.085,1.52,ARM_SLOPE,0.30),0.020,{'mixamorig:LeftArm':1.0},17),
 ('DALLE_B3',[(0.27,1.44),(0.19,1.44),(0.10,1.40),(0.17,1.345),(0.285,1.39)],_pl(0.140,1.345,0.128,1.44,0.12,0.10),0.018,{'epauliere':0.8,'mixamorig:LeftArm':0.2},18),
 ('DALLE_B4',[(0.36,1.42),(0.285,1.39),(0.21,1.36),(0.215,1.30),(0.30,1.325),(0.345,1.345)],_pl(0.150,1.30,0.160,1.42,0.30,0.25),0.018,{'epauliere':0.5,'mixamorig:LeftArm':0.5},19),
]
CAPE4=[
 # nom, contour (x,z) releve sur la planche quadrillee (bandes en eventail), devant?, decalage y, graine
 ('CAPE_FA',[(0.095,1.385),(0.130,1.372),(0.168,1.332),(0.190,0.787),(0.135,0.800),(0.078,0.808)],True,0.000,21),
 ('CAPE_FB',[(0.165,1.318),(0.198,1.310),(0.214,0.800),(0.186,0.792)],True,0.012,22),
 ('CAPE_BC',[(0.150,1.330),(0.215,1.330),(0.280,0.770),(0.215,0.778),(0.152,0.772)],False,0.000,23),
 ('CAPE_BB',[(0.190,1.325),(0.270,1.325),(0.362,0.795),(0.300,0.805),(0.215,0.800)],False,0.013,24),
 ('CAPE_BA',[(0.225,1.320),(0.290,1.320),(0.370,0.928),(0.320,0.920),(0.260,0.940)],False,0.026,25),
]
CAPE_EP=0.010
def corps_pose_bvh():
    from mathutils.bvhtree import BVHTree
    V,F,pc,Nv=deformed(); return BVHTree.FromPolygons([Vector(v) for v in V],F)
def cape4(bv):
    """Bandes rigides. Devant : sur le buste (FA, FB). Derriere : trois bandes en escalier, visibles de face sous le bras."""
    import random; out=[]; LINE={}
    for front in (True,False):
        sgn=-1 if front else 1; zs=np.linspace(1.38,0.78,13); need=[]
        for z in zs:
            best=None
            for x in np.linspace(0.06,0.19,9):
                h=bv.ray_cast(Vector((x,sgn*1.0,z)),Vector((0,-sgn,0)))
                if h[0] is not None: best=h[0].y if best is None else (min(best,h[0].y) if front else max(best,h[0].y))
            need.append(best if best is not None else np.nan)
        need=np.array(need); ok=~np.isnan(need)
        a,b=np.linalg.lstsq(np.c_[zs[ok],np.ones(ok.sum())],need[ok],rcond=None)[0]
        if not front: a=min(a,-0.03)          # la cape s'ecarte un peu vers le bas
        line=a*zs+b; off=(need[ok]-line[ok]).min() if front else (need[ok]-line[ok]).max()
        LINE[front]=(a,b+off)
    for name,pts,front,dy,seed in CAPE4:
        random.seed(seed); sgn=-1 if front else 1; a,b=LINE[front]
        yf=lambda z,a=a,b=b,sgn=sgn,dy=dy: a*z+b+sgn*(0.008+dy)
        zlo=min(z for x,z in pts); zhi=max(z for x,z in pts)
        # v5 : bas en lambeaux (dents irregulieres), d'apres le splash art
        topp=[q for q in pts if q[1]>zlo+0.12]; bot=sorted([q for q in pts if q[1]<=zlo+0.12],key=lambda q:-q[0]); nb=[]
        for a_,b_ in zip(bot[:-1],bot[1:]):
            nb.append(a_); n_=max(1,int(abs(a_[0]-b_[0])/0.022))
            for k_ in range(1,n_+1):
                t_=(k_-0.5)/n_; nb.append((a_[0]+(b_[0]-a_[0])*t_,a_[1]+(b_[1]-a_[1])*t_+(random.uniform(0.02,0.075) if k_%2 else -random.uniform(0.0,0.035))))
        nb.append(bot[-1]); pts=sorted(topp,key=lambda q:q[0])+nb
        o=dalle(name,[(x,yf(z),z) for x,z in pts],CAPE_EP,(0,sgn,0),bev=0.0025,seed=seed,notch=False)
        # anneaux intermediaires pour plier avec les os de cape
        bm=bmesh.new(); bm.from_mesh(o.data)
        for zc in (1.28,1.19,1.10,1.02,0.94):
            if zc<zlo+0.03 or zc>zhi-0.06: continue
            g=bm.verts[:]+bm.edges[:]+bm.faces[:]; bmesh.ops.bisect_plane(bm,geom=g,plane_co=(0,0,zc),plane_no=(0,0,1),dist=1e-5)
        bmesh.ops.triangulate(bm,faces=[f for f in bm.faces if len(f.verts)>4]); bm.to_mesh(o.data); bm.free(); o['n']=(0,sgn,0)
        out.append(o)
    return out
CAPE_LEG=dict(z0=1.00,z1=0.88,w=0.85)
def cape_w(front):
    fb='front' if front else 'back'
    def w(co):
        a=smoothstep((1.36-co.z)/0.10); b=smoothstep((1.12-co.z)/0.14)
        d={'mixamorig:Spine2':1-a,'cape_%s_1'%fb:a*(1-b),'cape_%s_2'%fb:a*b}
        if front:
            l=CAPE_LEG['w']*smoothstep((CAPE_LEG['z0']-co.z)/(CAPE_LEG['z0']-CAPE_LEG['z1']))
            d={k:v*(1-l) for k,v in d.items()}; d['mixamorig:LeftUpLeg']=l
        return d
    return w
BLOCS=[('BLOC_1','DALLE_F2','DALLE_B1',{'epauliere':0.7,'mixamorig:LeftArm':0.3}),('BLOC_2','DALLE_F3','DALLE_B2',{'mixamorig:LeftArm':1.0}),
       ('BLOC_3','DALLE_F4','DALLE_B3',{'mixamorig:LeftArm':1.0}),('BLOC_4','DALLE_F5','DALLE_B4',{'mixamorig:LeftArm':1.0})]
SUBS=['DALLE_F1']+[b[0] for b in BLOCS]+[c[0] for c in CAPE4]
OFFS={}
DW={}
def overlays(W=None):
    """Construit dalles et cape dans la pose de la planche et les fusionne au maillage (retour a la pose de liaison)."""
    W=W or DW
    f=obj('Fantassin'); f.hide_viewport=False; f.hide_set(False)
    for o in list(bpy.data.objects):
        if o.name.startswith(('DALLE','CAPE_','BLOC')): bpy.data.objects.remove(o)
    pose_planche(); bv=corps_pose_bvh(); new=[]
    capes=cape4(bv)
    from mathutils.bvhtree import BVHTree
    Vc=[];Fc=[]
    for o in capes:
        k=len(Vc); Vc+=[v.co.copy() for v in o.data.vertices]; Fc+=[[i+k for i in p_.vertices] for p_ in o.data.polygons]
    bvc=BVHTree.FromPolygons(Vc,Fc)
    D={}
    for name,pts,pl,th,w,seed in DALLES:
        o=dalle(name,[(x,pl(x,z),z) for x,z in pts],th,(0,-1 if 'F' in name[6] else 1,0.35),bev=0.006,seed=seed,notch=(name=='DALLE_F1'))
        k=poser_dalle(o,bv,clear=0.007); k2=poser_dalle(o,bvc,clear=0.003) if name[6:] in('F4','F5','B3','B4','F1') else 0
        if OFFS.get(name): o.data.transform(Matrix.Translation(Vector(o['n'])*OFFS[name]))
        D[name]=o
    new.append((D['DALLE_F1'],dict(W.get('DALLE_F1',{'epauliere':1.0})),None))
    for bn,a_,b_,w in BLOCS:
        bm=bmesh.new()
        for o in (D[a_],D[b_]):
            for v in o.data.vertices: bm.verts.new(v.co)
        r=bmesh.ops.convex_hull(bm,input=bm.verts[:]); bmesh.ops.delete(bm,geom=[v for v in bm.verts if not v.link_faces],context='VERTS')
        bmesh.ops.dissolve_limit(bm,angle_limit=math.radians(2.0),verts=bm.verts[:],edges=bm.edges[:])
        bmesh.ops.triangulate(bm,faces=[f_ for f_ in bm.faces if len(f_.verts)>4]); bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        o=new_obj(bn); bm.to_mesh(o.data); bm.free(); new.append((o,dict(W.get(bn,w)),None))
        bpy.data.objects.remove(D[a_]); bpy.data.objects.remove(D[b_])
    for o,(name,pts,front,dy,seed) in zip(capes,CAPE4): new.append((o,None,cape_w(front)))
    for k,(o,w,vary) in enumerate(new): finir_piece(o,w or {},vary,sub=k+1)
    reset_pose()
    bpy.ops.object.select_all(action='DESELECT')
    for o,_,_ in new:
        d=o.copy(); d.data=o.data.copy(); bpy.context.scene.collection.objects.link(d); d.select_set(True)
        o.hide_viewport=True; o.hide_render=True
    f.select_set(True); bpy.context.view_layer.objects.active=f; bpy.ops.object.join()
    return len(new)

# groupes : collier et toit sur la clavicule (os 'epauliere'), dalles du bras rigides avec le bras
_CL={'epauliere':1.0}; _AR={'mixamorig:LeftArm':1.0}
DW.update({'DALLE_F1':_CL,'DALLE_F2':_CL,'DALLE_B1':_CL,'DALLE_F3':_AR,'DALLE_B2':_AR,'DALLE_F4':_AR,'DALLE_B3':_AR,'DALLE_F5':_AR,'DALLE_B4':_AR})
def pilote_cape(k1=0.7,k2=0.4,phi0=30.0):
    """Regle de pilotage des os de cape (a reprendre telle quelle dans le jeu, phase 2) : la bande de devant se releve avec la cuisse gauche."""
    r=rig(); t=(hp('LeftLeg')-hp('LeftUpLeg')).normalized(); phi=math.degrees(math.atan2(-t.y,-t.z))
    a=max(0.0,phi-phi0)
    if a>0: rot_raw('cape_front_1',(1,0,0),-a*k1); rot_raw('cape_front_2',(1,0,0),-a*k2)
    return phi
