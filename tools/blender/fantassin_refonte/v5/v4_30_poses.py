# ================================================================= v4 : poses de controle et interpenetrations
TEST_POSES=('A','T','planche','bras_leves','bras_avant','accroupi','fente','torsion','coudes','poings')
def pose(name,pilote=False,suivi=False):
    """pilote=False : os de cape au repos, comme dans le jeu aujourd'hui (aucun clip ne les anime)."""
    if name=='planche': pose_planche(); return
    set_pose(POSES[name])
    if name=='poings': fist('Left'); fist('Right')
    if name=='garde': fist('Right')
    if name=='T': pose_T()
    if pilote: pilote_cape()
def penetrations(poses=TEST_POSES,tol=0.003,pilote=False):
    out={}
    for p in poses:
        pose(p,pilote=pilote); o,worst,n=penetration(tol); out[p]=(o,worst)
    reset_pose(); return out
def tableau_pen(R):
    ks=sorted({k for o,w in R.values() for k in o})
    lines=['pose | '+' | '.join(ks)+' | pire (mm)']
    for p,(o,w) in R.items(): lines.append(p+' | '+' | '.join(str(o.get(k,0)) for k in ks)+' | %.1f'%(w*1000))
    return '\n'.join(lines)

def pen_sub(tol=0.003):
    """Sommets des dalles et de la cape enfonces dans la couche corps, par piece."""
    from mathutils.bvhtree import BVHTree
    f=obj('Fantassin'); dg=bpy.context.evaluated_depsgraph_get(); ev=f.evaluated_get(dg); me=ev.to_mesh()
    V=[ev.matrix_world@v.co for v in me.vertices]; F=[list(p_.vertices) for p_ in me.polygons]
    pc=np.zeros(len(F),dtype=np.int32); me.attributes['piece'].data.foreach_get('value',pc); sb=np.zeros(len(F),dtype=np.int32); me.attributes['sub'].data.foreach_get('value',sb); ev.to_mesh_clear()
    base=[MATS.index(m) for m in ('peau','tunique','pantalon')]; bv=BVHTree.FromPolygons(V,[f_ for f_,c in zip(F,pc) if c in base])
    vs={}
    for f_,k in zip(F,sb):
        if k>0:
            for i in f_: vs[i]=k
    out={}; worst={}
    for i,k in vs.items():
        pt,nr,fi,d=bv.find_nearest(V[i])
        if pt is None: continue
        sd=(V[i]-pt).dot(nr)
        if sd<-tol: n=SUBS[k-1]; out[n]=out.get(n,0)+1; worst[n]=min(worst.get(n,0),sd)
    return out,worst
def pen_sub_all(poses=TEST_POSES,tol=0.003,pilote=False):
    R={}
    for p in poses:
        pose(p,pilote=pilote); R[p]=pen_sub(tol)
    reset_pose(); return R
CAND_W=[(1.0,0.0),(0.8,0.2),(0.65,0.35),(0.5,0.5),(0.35,0.65),(0.2,0.8),(0.0,1.0)]
def regler_dalles(poses=TEST_POSES,verbose=True):
    """Pour chaque dalle, cherche le partage clavicule (os 'epauliere') / bras qui traverse le moins le corps sur toutes les poses."""
    score={}
    for ce,ca in CAND_W:
        w={}
        if ce>0: w['epauliere']=ce
        if ca>0: w['mixamorig:LeftArm']=ca
        build4(); overlays({d[0]:w for d in DALLES}); R=pen_sub_all(poses)
        for d in DALLES:
            n=d[0]; tot=sum(R[p][0].get(n,0) for p in poses); wd=min([R[p][1].get(n,0) for p in poses]); score.setdefault(n,[]).append((tot,round(wd*1000,1),(ce,ca)))
    best={}
    for n,L in score.items():
        b=min(L,key=lambda t:(t[0],-t[1])); best[n]={k:v for k,v in (('epauliere',b[2][0]),('mixamorig:LeftArm',b[2][1])) if v>0}
        if verbose: print(n,[(t[0],t[1]) for t in L],'->',b[2])
    return best

def ajuster_dalles(poses=TEST_POSES,it=6,cap=0.016,verbose=True):
    """Ecarte chaque dalle le long de sa normale (dans la pose de la planche) de la profondeur maximale mesuree sur toutes les poses."""
    hist=[]
    for k in range(it):
        build4(); overlays(); R=pen_sub_all(poses); tot=0
        for d in DALLES:
            n=d[0]; c=sum(R[p][0].get(n,0) for p in poses); wd=min([R[p][1].get(n,0) for p in poses]); tot+=c
            if c: OFFS[n]=min(cap,OFFS.get(n,0)+(-wd)*0.8+0.002)
        hist.append(tot)
        if verbose: print(k,tot,{n:round(v*1000,1) for n,v in OFFS.items()})
        if tot==0: break
    return hist

# ----------------------------------------------------------------- volume de collision ferme (corps habille)
PROXY={}
def proxy_build():
    """Corps ferme (maillage de base) gonfle jusqu'a la surface exterieure des habits ajustes : sert de volume de reference pour les traversees."""
    body=obj('CORPS'); me=body.data; n=len(me.vertices)
    shells=[o for o in bpy.data.objects if o.type=='MESH' and (o.name in('TUNIQUE','PANTALON','BRASSARD','BANDAGE_POIGNET','BOTTE_L','BOTTE_R','CHEVEUX_COQUE'))]
    bv=bvh_of(shells); V0=np.array([v.co[:] for v in me.vertices]); N0=np.array([v.normal[:] for v in me.vertices]); off=np.zeros(n)
    for i in range(n):
        h=bv.ray_cast(Vector(V0[i])+Vector(N0[i])*0.0005,Vector(N0[i]),0.04)
        if h[0] is not None: off[i]=h[3]+0.0005
    E=np.array([e.vertices[:] for e in me.edges])
    for _ in range(1):
        acc=np.zeros(n); cnt=np.zeros(n); np.add.at(acc,E[:,0],off[E[:,1]]); np.add.at(acc,E[:,1],off[E[:,0]]); np.add.at(cnt,E[:,0],1); np.add.at(cnt,E[:,1],1)
        off=np.maximum(off,0.6*acc/np.maximum(cnt,1))
    V=V0+N0*off[:,None]; names=[g.name for g in body.vertex_groups]; K=6; idx=np.zeros((n,K),dtype=np.int32); w=np.zeros((n,K))
    for v in me.vertices:
        gs=sorted(v.groups,key=lambda g:-g.weight)[:K]
        for k,g in enumerate(gs): idx[v.index,k]=g.group; w[v.index,k]=g.weight
    w/=np.maximum(w.sum(1,keepdims=True),1e-9)
    PROXY.update(V=V,F=[list(p_.vertices) for p_ in me.polygons],idx=idx,w=w,names=names,off=off)
    return float(off.mean()),float(off.max())
def proxy_bvh():
    from mathutils.bvhtree import BVHTree
    SM=skin_mats(); P=PROXY; M=np.array([np.array(SM[n]) if n in SM else np.eye(4) for n in P['names']])   # (B,4,4)
    Vh=np.c_[P['V'],np.ones(len(P['V']))]; out=np.zeros((len(Vh),3))
    for k in range(P['idx'].shape[1]):
        Mk=M[P['idx'][:,k]]; out+=P['w'][:,k,None]*np.einsum('nij,nj->ni',Mk,Vh)[:,:3]
    return BVHTree.FromPolygons([Vector(v) for v in out],P['F']),out
def _inside(bv,p,tol):
    pt,nr,fi,d=bv.find_nearest(p)
    if pt is None: return 0.0
    sd=(p-pt).dot(nr)
    if sd<-tol:      # confirmation par parite de rayons (le volume peut se replier sous l'aisselle)
        odd=0
        for dr in (Vector((0.3,0.2,0.93)),Vector((-0.5,0.7,-0.5)),Vector((0.8,-0.5,0.33))):
            dr=dr.normalized(); q=p.copy(); c=0
            for _ in range(40):
                h=bv.ray_cast(q,dr)
                if h[0] is None: break
                c+=1; q=h[0]+dr*1e-5
            odd+=c%2
        if odd<2: return 0.0
    return sd
def pen_sub(tol=0.003):
    """Sommets des dalles et de la cape enfonces de plus de tol dans le volume du corps habille, par piece."""
    if not PROXY: proxy_build()
    bv,_=proxy_bvh()
    f=obj('Fantassin'); dg=bpy.context.evaluated_depsgraph_get(); ev=f.evaluated_get(dg); me=ev.to_mesh()
    V=[ev.matrix_world@v.co for v in me.vertices]; F=[list(p_.vertices) for p_ in me.polygons]
    sb=np.zeros(len(F),dtype=np.int32); me.attributes['sub'].data.foreach_get('value',sb); ev.to_mesh_clear()
    vs={}
    for f_,k in zip(F,sb):
        if k>0:
            for i in f_: vs[i]=k
    out={}; worst={}
    for i,k in vs.items():
        sd=_inside(bv,V[i],tol)
        if sd<-tol: n=SUBS[k-1]; out[n]=out.get(n,0)+1; worst[n]=min(worst.get(n,0),sd)
    return out,worst
def penetration(tol=0.003):
    """v4 : tous les accessoires (hors peau, tunique, pantalon, cheveux, yeux) contre le volume ferme du corps habille."""
    if not PROXY: proxy_build()
    bv,_=proxy_bvh(); V,F,pc,Nv=deformed(); base=[MATS.index(m) for m in ('peau','tunique','pantalon','cheveux','oeil','bandage','botte','semelle')]
    grp={}
    for f_,c in zip(F,pc):
        if c%100 not in base and not (c%100==MATS.index('cuir_noir') and c<100):
            for i in f_: grp[i]=MATS[c%100]
    out={}; worst=0
    for i,g in grp.items():
        sd=_inside(bv,Vector(V[i]),tol)
        if sd<-tol: out[g]=out.get(g,0)+1; worst=min(worst,sd)
    return out,round(worst,4),len(grp)

def depen(poses=('A','T','planche','bras_leves','bras_avant','torsion','coudes','poings'),passes=4,tol=0.003,maxmove=0.045,cape_poses=('A','T','planche','bras_leves','bras_avant','coudes','poings','torsion')):
    """Corrige dans la pose de liaison les sommets des dalles et de la cape qui s'enfoncent dans le corps habille, pose par pose."""
    if not PROXY: proxy_build()
    f=obj('Fantassin'); me=f.data; names=[g.name for g in f.vertex_groups]
    sb=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['sub'].data.foreach_get('value',sb)
    vs={}
    for p_,k in zip(me.polygons,sb):
        if k>0:
            for i in p_.vertices: vs[i]=k
    moved={}; log=[]
    for it in range(passes):
        tot=0
        for pn in poses:
            pose(pn); bv,_=proxy_bvh(); SM=skin_mats()
            for i,k in vs.items():
                if SUBS[k-1].startswith('CAPE') and pn not in cape_poses: continue
                v=me.vertices[i]; M=Matrix(((0,0,0,0),)*4)
                for g in v.groups: M=M+SM[names[g.group]]*g.weight
                p=M@v.co; sd=_inside(bv,p,tol)
                if sd<-tol:
                    pt,nr,fi,d=bv.find_nearest(p); dl=nr*(-sd+0.001)
                    if moved.get(i,0)+dl.length>maxmove: continue
                    v.co=v.co+M.to_3x3().inverted()@dl; moved[i]=moved.get(i,0)+dl.length; tot+=1
        log.append(tot)
        if tot==0: break
    reset_pose(); me.update(); return log,len(moved),round(max(moved.values())*1000,1) if moved else 0

def ov_png(name,m,r):
    o=np.zeros(m.shape+(4,),np.float32); o[...,3]=1; o[...,0]=m&~r; o[...,1]=m&r; o[...,2]=r&~m; img=o[::-1]
    im=bpy.data.images.new('ov',img.shape[1],img.shape[0]); im.pixels.foreach_set(img.ravel()); im.filepath_raw=W+"\\renders\\"+name+".png"; im.file_format='PNG'; im.save(); bpy.data.images.remove(im)
def fit(name='ov',keys=('face','dos')):
    R_=fit_report(); out={}
    for k in keys: ov_png('%s_%s'%(name,k),R_[k][1],R_[k][2]); out[k]=R_[k][0]
    return out,R_
def construire():
    build4(); overlays(); return depen()

def corriger_aisselles(marge=0.012,maxmove=0.10):
    """Dans la pose de la planche, ramene la membrane sous le bras (pectoral, dorsal) sur le contour de la planche nettoyee, puis reporte en pose de liaison."""
    f=obj('Fantassin'); me=f.data; names=[g.name for g in f.vertex_groups]; pose_planche(); SM=skin_mats()
    sb=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['sub'].data.foreach_get('value',sb); body=set()
    for p_,k in zip(me.polygons,sb):
        if k==0: body.update(p_.vertices)
    ref=ref_mask(back=False,nett=True); n=0; mx=0
    def col_under(px):      # dessous du bras : premiere ligne sans planche en descendant depuis l'axe du bras
        y=int(round(YFEET-1.41*SPX))
        while y<IMH-1 and ref[y,px]: y+=1
        return (YFEET-y)/SPX
    def row_flank(py,sx):   # flanc : derniere colonne de planche en partant du centre
        x=IMW//2
        while 0<x<IMW-1 and ref[py,x]: x+=sx
        return (x-IMW/2)/SPX
    for i in body:
        v=me.vertices[i]; M=Matrix(((0,0,0,0),)*4)
        for g in v.groups: M=M+SM[names[g.group]]*g.weight
        p=M@v.co
        if not (0.15<abs(p.x)<0.37 and 1.10<p.z<1.40): continue
        sx=1 if p.x>0 else -1; px=int(round(p.x*SPX+IMW/2)); py=int(round(YFEET-p.z*SPX))
        if ref[py,px]: continue
        zu=col_under(px)-marge; xf=row_flank(py,sx)-sx*marge
        if p.z>=zu or abs(p.x)<=abs(xf): continue
        dz=zu-p.z; dx=xf-p.x
        if min(abs(dz),abs(dx))<0.012: d=Vector((0,0,dz)) if abs(dz)<abs(dx) else Vector((dx,0,0))
        else:        # au coeur de la membrane : vers le coin de l'aisselle
            xc=row_flank(int(round(YFEET-(1.30)*SPX)),sx)-sx*marge; zc=col_under(int(round((xc+sx*0.03)*SPX+IMW/2)))-marge
            d=Vector((xc-p.x,0,zc-p.z))
        if d.length>maxmove: continue
        v.co=v.co+M.to_3x3().inverted()@d; n+=1; mx=max(mx,d.length)
    reset_pose(); me.update(); return n,round(mx*1000,1)
def construire():
    build4(); overlays(); a=corriger_aisselles(); return depen(),a

LAMES_T=dict(dx=0.0,dz=0.0,s=1.0)
def placer_lames(dx=None,dz=None,s=None):
    """Place le noeud Lames (enfant de Spine2) : decalage et echelle uniforme autour du croisement des lames."""
    if dx is not None: LAMES_T.update(dx=dx,dz=dz,s=s)
    l=obj('Lames'); c=Vector((0.0,0.22,1.33)); t=LAMES_T
    l.matrix_world=Matrix.Translation(Vector((-0.024+t['dx'],0.022,t['dz']))+c)@Matrix.Scale(t['s'],4)@Matrix.Translation(-c)
    bpy.context.view_layer.update()
def regler_lames():
    """Cherche le placement des lames qui colle le mieux a la silhouette de la planche (face + dos)."""
    pose_planche(); V,F,pc,Nv=deformed(); o=obj('Cheveux'); base={}; ref={}
    for back in (False,True):
        m=raster(to_px(V,back),F)
        Vw=np.array([(o.matrix_world@v.co)[:] for v in o.data.vertices]); m|=raster(to_px(Vw,back),[list(p.vertices) for p in o.data.polygons]); base[back]=m; ref[back]=ref_mask(back=back,nett=False)
    l=obj('Lames'); Fl=[list(p.vertices) for p in l.data.polygons]; best=None
    for s in (1.0,1.04,1.08,1.12):
        for dz in (0.0,0.015,0.03,0.045):
            for dx in (-0.015,0.0,0.015):
                placer_lames(dx,dz,s); Vl=np.array([(l.matrix_world@v.co)[:] for v in l.data.vertices]); sc=0
                for back in (False,True): sc+=iou(base[back]|raster(to_px(Vl,back),Fl),ref[back])
                if best is None or sc>best[0]: best=(sc,dx,dz,s)
    placer_lames(*best[1:]); reset_pose(); return best

_pose_planche3=pose_planche
PLANCHE_ARM=dict(L=2.0,R=2.0)
def pose_planche():
    """v4 : comme la v3, bras tres legerement plus bas (releve sur la planche)."""
    _pose_planche3(); rot('LeftArm',(0,1,0),PLANCHE_ARM['L']); rot('RightArm',(0,1,0),-PLANCHE_ARM['R'])
