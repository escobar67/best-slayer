
# ================= v6b : corrections de forme par champs sur la cage du multires (les details sculptes suivent), camera calee sur le splash
LM_SPLASH=dict(oeil_R=(98,114),oeil_L=(141,104),nez=(120,116),sous_nez=(121,126),bouche=(127,137),coin_R=(110,148),coin_L=(145,140),menton=(129,169),oreille_R=(81,152),oreille_L=(178,128))   # pixels du recadrage 240x240
def cam_set(az=0,elev=0,roll=0,dist=2,lens=110,target=(0,-0.05,1.66),res=(600,600),ortho=None,shift=(0,0)):
    sc=bpy.context.scene; cam=bpy.data.objects.get('CAM6')
    if cam is None: cam=bpy.data.objects.new('CAM6',bpy.data.cameras.new('CAM6')); sc.collection.objects.link(cam)
    a=math.radians(az); e=math.radians(elev); t=Vector(target); eye=t+Vector((math.sin(a)*math.cos(e),-math.cos(a)*math.cos(e),math.sin(e)))*dist
    q=(t-eye).to_track_quat('-Z','Y'); q=q@Quaternion((0,0,1),math.radians(roll)); cam.rotation_euler=q.to_euler(); cam.location=eye
    cam.data.lens=lens; cam.data.clip_start=0.05; cam.data.clip_end=30; cam.data.type='PERSP'; sc.camera=cam
    if ortho: cam.data.type='ORTHO'; cam.data.ortho_scale=ortho
    cam.data.shift_x,cam.data.shift_y=shift
    sc.render.resolution_x,sc.render.resolution_y=res; sc.render.resolution_percentage=100; return cam
def cam_splash(az=10,elev=-26,roll=-13,ipd=44.2,eyes=((-0.0316,-0.130,1.678),(0.0316,-0.130,1.678))):
    """Camera orthographique calee : les deux yeux du modele tombent sur ceux du splash."""
    cam=cam_set(az=az,elev=elev,roll=roll,dist=2.0,target=(0,-0.13,1.678),ortho=1.0); bpy.context.view_layer.update(); M=cam.matrix_world.inverted()
    a=M@Vector(eyes[0]); b=M@Vector(eyes[1]); S=(b-a).xy.length/(ipd/240.0); mid=(a+b)/2
    cx=(119.5-120)/240.0; cy=(120-109)/240.0     # position voulue du milieu des yeux (fraction de l'image, centre = 0)
    CAMS['splash']=dict(az=az,elev=elev,roll=roll,dist=2.0,target=(0,-0.13,1.678),ortho=S,shift=(mid.x/S-cx,mid.y/S-cy)); return CAMS['splash'],math.degrees(math.atan2((b-a).y,(b-a).x))
def proj(p,size=512):
    cam=bpy.data.objects['CAM6']; M=cam.matrix_world.inverted(); q=M@Vector(p); S=cam.data.ortho_scale; return ((q.x/S-cam.data.shift_x)+0.5)*size,(0.5-(q.y/S-cam.data.shift_y))*size
def _croix(a,x,y,col,r=5):
    x=int(round(x)); y=int(round(y)); H,W=a.shape[:2]
    if 0<=x<W and 0<=y<H: a[max(0,y-r):y+r+1,max(0,x-1):x+1]=col; a[max(0,y-1):y+1,max(0,x-r):x+r+1]=col
def cmp(name,vis=None,engine='BLENDER_WORKBENCH',size=512,alpha=0.5,marques=True):
    """Comparaison : splash | modele a l'angle du splash (croix = reperes du splash) | superposition | face | 3/4 sain | 3/4 consume."""
    vis=vis or VIS6
    if bpy.context.mode=='SCULPT': sculpt_off()
    for o in bpy.context.scene.collection.objects:
        if o.type in('MESH','CURVES'): v=o.name in vis; o.hide_viewport=not v; o.hide_render=not v
    sp=splash_crop(size); T=[sp.copy()]
    R=lambda c,**kw: _resize(_img_np(rend('_c_'+c+str(kw.get('az','')),c,engine,res=(size,size),**kw))[...,:3],size,size)
    a=R('splash'); b=a.copy()
    if marques:
        for k,(x,y) in LM_SPLASH.items(): _croix(b,x*size/240,y*size/240,(1,0.9,0)); _croix(T[0],x*size/240,y*size/240,(1,0.9,0))
    T.append(b); T.append(sp*alpha+a*(1-alpha)); T.append(R('face')); T.append(R('34')); T.append(R('34',az=35))
    out=np.zeros((2*size,3*size,3),dtype=np.float32)
    for i,t in enumerate(T): out[(i//3)*size:(i//3+1)*size,(i%3)*size:(i%3+1)*size]=t
    p=W6+"\\renders\\"+name+".jpg"; _save_np(out,p); return p

FB=dict(k=0.78,z_oeil=1.675,z_menton=1.556,z_cou=1.47,levre_sup=0.0064,
        levre_inf_y=-0.011,sillon_y=-0.008,menton_y=-0.012,levre_sup_y=0.003,nez_x=0.42,nez_pointe_y=0.002,
        bouche_x=0.0,machoire_v=0.006,joue_creux=0.003,face_x=0.06,arcade_dz=-0.003,arcade_dy=-0.0008,arcade_med=-0.0015,paup_dz=-0.0028,cou=0.15)
def _g(v,c,s): return np.exp(-((v-c)/s)**2)
def forme_b(P,F=None):
    """Champs lisses appliques a la cage : coordonnees d'origine (v6), la compression verticale du bas du visage vient en dernier."""
    F=F or FB; P=P.copy(); x,y,z=P[:,0].copy(),P[:,1].copy(),P[:,2].copy(); ax=np.abs(x); sx=np.sign(x); dx=np.zeros(len(P)); dy=np.zeros(len(P)); dz=np.zeros(len(P))
    front=_ss(-0.085,-0.115,y)
    # levre superieure plus courte : la bouche remonte
    b=np.where(z>1.6035,np.clip((1.632-z)/(1.632-1.6035),0,1),np.clip((z-1.566)/(1.6035-1.566),0,1)); b=b*b*(3-2*b); dz+=F['levre_sup']*b*_ss(0.050,0.030,ax)*front
    # profil : levre superieure en retrait, levre inferieure, sillon et menton en avant
    wx=_g(ax,0,0.026)
    dy+=F['levre_sup_y']*_g(z,1.616,0.008)*_g(ax,0,0.020)*front
    dy+=F['levre_inf_y']*_g(z,1.596,0.0055)*_g(ax,0,0.020)*front
    dy+=F['sillon_y']*_g(z,1.588,0.006)*wx*front
    dy+=F['menton_y']*_g(z,1.572,0.014)*_g(ax,0,0.030)*_ss(-0.060,-0.100,y)
    # nez : ailes resserrees, pointe moins bulbeuse
    wn=_g(z,1.645,0.014)*_ss(-0.120,-0.136,y); dx+=-x*F['nez_x']*wn; dy+=F['nez_pointe_y']*_g(z,1.646,0.008)*_g(ax,0,0.012)*_ss(-0.145,-0.155,y)
    # bouche plus etroite
    wb=_g(z,1.6035,0.012)*_ss(-0.105,-0.125,y)*_ss(0.050,0.030,ax); dx+=-x*F['bouche_x']*wb
    # machoire en V, joues creuses
    wj=_ss(1.625,1.595,z)*_ss(1.545,1.565,z)*_ss(-0.02,-0.06,y)*_ss(0.015,0.040,ax); dx+=-sx*F['machoire_v']*wj
    dx+=-x*F.get('face_x',0)*_ss(1.668,1.650,z)*_ss(1.575,1.590,z)*_ss(-0.01,-0.05,y)*_ss(0.020,0.045,ax)
    dx+=-sx*F['joue_creux']*np.exp(-(((np.c_[ax,y,z]-np.array([0.052,-0.090,1.618]))/np.array([0.014,0.022,0.016]))**2).sum(1)); 
    # arcade sourciliere basse et froncee, paupiere superieure plus basse
    zb=1.698+0.003*_ss(0.01,0.05,ax); wa=_g(z,zb,0.008)*_ss(0.066,0.050,ax)*_ss(-0.095,-0.115,y); med=_ss(0.040,0.012,ax)
    dz+=(F['arcade_dz']+F['arcade_med']*med)*wa; dy+=F['arcade_dy']*wa*(0.5+0.5*med)
    s_=(ax-0.0195)/(0.0458-0.0195); zc=1.6755+(1.6808-1.6755)*np.clip(s_,0,1); zU=zc+0.0035*np.sin(np.pi*np.clip(s_,0,1))**0.75
    wp=_ss(-0.15,0.15,s_)*_ss(1.15,0.85,s_)*_ss(-0.0015,0.0005,z-zU)*_ss(0.012,0.004,z-zU)*_ss(-0.100,-0.112,y); dz+=F['paup_dz']*wp; dy+=F['paup_dz']*0.3*wp
    # cou plus fin
    wc=_ss(1.455,1.50,z)*_ss(1.575,1.535,z)*np.where(y<-0.03,_ss(1.56,1.53,z),1.0); dx+=-x*F['cou']*wc; dy+=-(y+0.019)*F['cou']*wc
    x=x+dx; y=y+dy; z=z+dz
    # compression verticale du bas du visage (splash : visage compact), le dessous du menton et le cou suivent
    k=F['k']; z0=F['z_oeil']; zm=F['z_menton']; zc_=F['z_cou']; zm2=z0-k*(z0-zm)
    zn=np.where(z>=z0,z,np.where(z>=zm,z0-k*(z0-z),zc_+(z-zc_)*(zm2-zc_)/(zm-zc_))); zn=np.where(z<zc_,z,zn)
    w=_ss(0.005,-0.055,y)*np.where(z<zm,_ss(-0.02,-0.06,y)*0+1,1)
    z=z+(zn-z)*w
    return np.c_[x,y,z]
def appliquer(F=None):
    if bpy.context.mode=='SCULPT': sculpt_off()
    o=bpy.data.objects['TETE6']; P0=np.load(W6+r"\base_P0.npy"); Q=forme_b(P0,F); o.data.vertices.foreach_set('co',Q.ravel()); o.data.update()
    d=np.linalg.norm(Q-P0,axis=1); return round(float(d.max())*1000,1)

def gros(name,views=((0,0),(-35,0),(35,0),(-90,0)),target=(0,-0.10,1.645),ortho=0.20,size=512,engine='BLENDER_WORKBENCH',vis=None):
    """Gros plans orthographiques (azimut, elevation) cote a cote."""
    vis=vis or VIS6
    if bpy.context.mode=='SCULPT': sculpt_off()
    for o in bpy.context.scene.collection.objects:
        if o.type in('MESH','CURVES'): v=o.name in vis; o.hide_viewport=not v; o.hide_render=not v
    T=[]
    for i,(az,el) in enumerate(views):
        CAMS['_g']=dict(az=az,elev=el,roll=0,dist=2.0,target=target,ortho=ortho); T.append(_resize(_img_np(rend('_g%d'%i,'_g',engine,res=(size,size)))[...,:3],size,size))
    out=np.concatenate(T,axis=1); p=W6+"\\renders\\"+name+".jpg"; _save_np(out,p); return p

def niveau3():
    """Copie du sculpt au niveau le plus fin (objet TETE6_N3) : ses sommets se modifient en numpy, puis reshape()."""
    if bpy.context.mode=='SCULPT': sculpt_off()
    if 'TETE6_N3' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['TETE6_N3'])
    s=bpy.data.objects['TETE6']; s.hide_viewport=False; m=s.modifiers['Multires']; m.levels=m.total_levels; dg=bpy.context.evaluated_depsgraph_get(); me=bpy.data.meshes.new_from_object(s.evaluated_get(dg)); me.name='TETE6_N3'
    o=bpy.data.objects.new('TETE6_N3',me); bpy.context.scene.collection.objects.link(o); P=np.zeros(len(me.vertices)*3); me.vertices.foreach_get('co',P); return o,P.reshape(-1,3)
def reshape(P):
    """Ecrit les positions P dans le multires de TETE6 (niveau le plus fin)."""
    o=bpy.data.objects['TETE6_N3']; o.data.vertices.foreach_set('co',P.ravel()); o.data.update(); s=bpy.data.objects['TETE6']; w,a,r,rv=v3d()
    with bpy.context.temp_override(window=w,area=a,region=r):
        for x in bpy.context.view_layer.objects: x.select_set(False)
        o.hide_viewport=False; s.hide_viewport=False; o.hide_set(False); s.hide_set(False); o.select_set(True); s.select_set(True); bpy.context.view_layer.objects.active=s
        res=bpy.ops.object.multires_reshape(modifier='Multires')
    o.hide_viewport=True; o.hide_render=True; return res

# ----------------------------------------------------------------- sculpt analytique au niveau fin (bouche)
MB=dict(W=0.0235,z0=1.6245,coin=0.0018,tub=0.0008,hu=0.0080,hl=0.0092,pu=0.0030,pl=0.0052,muzzle=0.0020,sillon=-0.0030,menton=0.0030,z_menton=1.598,ligne=-0.0011,fossette=-0.0035,philtrum=-0.0011,asym=0.0010,
        reg=dict(x=0.038,z0=1.606,z1=1.637))
def base_lisse(P,x1,z0,z1,bord=0.008,ymax=-0.105):
    """Remplace la zone par une surface polynomiale lisse ajustee (efface les anciens reliefs) ; renvoie P et le poids."""
    x,y,z=P[:,0],P[:,1],P[:,2]; ax=np.abs(x); m=(ax<x1+bord)&(z>z0-bord)&(z<z1+bord)&(y<ymax)
    X=x[m]/0.03; Z=(z[m]-(z0+z1)/2)/0.02; A=np.c_[np.ones(m.sum()),X**2,X**4,Z,Z*X**2,Z**2,Z**2*X**2,Z**3]; c=np.linalg.lstsq(A,y[m],rcond=None)[0]; yf=A@c
    w=_ss(x1+bord,x1-bord*0.5,ax[m])*_ss(z0-bord,z0+bord*0.5,z[m])*_ss(z1+bord,z1-bord*0.5,z[m]); Q=P.copy(); Q[m,1]=y[m]+(yf-y[m])*w; W=np.zeros(len(P)); W[m]=w; return Q,W
def levres(P,M=None):
    M=M or MB; Q=P.copy(); x,y,z=Q[:,0],Q[:,1],Q[:,2]; W=M['W']; s=x/W; a=np.abs(s); m=(np.abs(x)<0.05)&(z>1.58)&(z<1.65)&(y<-0.10)
    zl=M['z0']-M['coin']*np.clip(a,0,1.3)**1.6-M['tub']*np.exp(-(s/0.18)**2)-M['asym']*np.clip(-s,0,1.3); t=z-zl
    k=np.clip(1-np.clip(a,0,1)**2.2,0,1)**0.5; bow=np.exp(-((a-0.25)/0.2)**2)-0.5*np.exp(-(s/0.12)**2)
    hu=np.maximum(M['hu']*k*(0.82+0.22*bow),1e-5); hl=np.maximum(M['hl']*np.clip(1-np.clip(a,0,1)**2,0,1)**0.8,1e-5)
    tu=np.clip(t/hu,0,1); tl=np.clip(-t/hl,0,1)
    d=np.where(t>=0,M['pu']*k*np.sin(np.pi*tu**0.7)**0.9*(t<hu),M['pl']*k*np.sin(np.pi*tl**0.75)**0.9*(-t<hl))
    d=d+M['ligne']*np.exp(-(t/0.0014)**2)*_ss(1.12,0.95,a)
    xc=W*1.03; zc=M['z0']-M['coin']*1.03**1.6
    for sg in (1,-1): d=d+M['fossette']*np.exp(-(((x-sg*xc)/0.0038)**2+((z-(zc-(M['asym'] if sg<0 else 0)))/0.0042)**2))
    zt=M['z0']+M['hu']; d=d+M['philtrum']*np.exp(-(x/0.0034)**2)*_ss(zt-0.001,zt+0.002,z)*_ss(1.6425,1.6385,z)+0.0005*np.exp(-((np.abs(x)-0.0062)/0.0025)**2)*_ss(zt-0.001,zt+0.002,z)*_ss(1.6425,1.6385,z)
    zs=M['z0']-M['hl']-0.0035; d=d+M['sillon']*np.exp(-((z-zs)/0.0038)**2)*np.exp(-(x/0.018)**2)
    d=d+M['menton']*np.exp(-((z-M['z_menton'])/0.010)**2-(x/0.017)**2)
    Q[m,1]=y[m]-d[m]; return Q
def bouche(M=None,lisser=True):
    M=M or MB; o,P=niveau3(); r=M['reg']
    if lisser: P,w=base_lisse(P,r['x'],r['z0'],r['z1'])
    Q=levres(P,M); reshape(Q); return round(float(np.abs(Q-P).max())*1000,2)

def refaire(F=None,M=None,etapes=('champs','bouche')):
    """Repart du sculpt v6 intact (maillage TETE6_V6) et rejoue les corrections v6b."""
    if bpy.context.mode=='SCULPT': sculpt_off()
    o=bpy.data.objects['TETE6']; old=o.data; o.data=bpy.data.meshes['TETE6_V6'].copy(); o.data.name='TETE6'
    if old.users==0: bpy.data.meshes.remove(old)
    r={}
    if 'champs' in etapes: r['champs_mm']=appliquer(F)
    if 'bouche' in etapes: r['bouche_mm']=bouche(M)
    for nm in etapes:
        if nm in ETAPES: r[nm]=ETAPES[nm]()
    return r
ETAPES={}

def bouche(M=None,lisser=True):
    M=M or MB; o,P=niveau3(); r=M['reg']
    if lisser: P,w=base_lisse(P,r['x'],r['z0'],r['z1'],bord=0.012)
    x,y,z=P[:,0],P[:,1],P[:,2]; P[:,1]=y-M.get('muzzle',0)*np.exp(-(x/0.030)**2-((z-M['z0'])/0.017)**2)*(y<-0.10)
    Q=levres(P,M); reshape(Q); return round(float(np.abs(Q-P).max())*1000,2)

def lisser(P,w,iters=40,lam=0.6):
    """Lissage laplacien pondere (equivalent d'une brosse Smooth passee sur un masque) au niveau fin."""
    me=bpy.data.objects['TETE6_N3'].data; E=np.zeros(len(me.edges)*2,dtype=np.int32); me.edges.foreach_get('vertices',E); E=E.reshape(-1,2); n=len(P)
    deg=np.bincount(E.ravel(),minlength=n).astype(float); bnd=np.zeros(n,bool)
    ec=np.zeros(len(me.loops),dtype=np.int32); me.loops.foreach_get('edge_index',ec); cnt=np.bincount(ec,minlength=len(E)); be=E[cnt==1]; bnd[be.ravel()]=True
    w=np.where(bnd,0,w)*lam; Q=P.copy(); act=w>1e-4
    for it in range(iters):
        S=np.zeros_like(Q)
        for k in range(3): S[:,k]=np.bincount(E[:,0],weights=Q[E[:,1],k],minlength=n)+np.bincount(E[:,1],weights=Q[E[:,0],k],minlength=n)
        A=S/np.maximum(deg,1)[:,None]; Q[act]+=(A[act]-Q[act])*w[act,None]
    return Q
def dist_polys(p,lines):
    best=np.full(len(p),1e9)
    for pts in lines:
        pts=np.asarray(pts,float)
        for a,b in zip(pts[:-1],pts[1:]):
            d=b-a; l2=float(d@d)+1e-12; t=np.clip(((p-a)@d)/l2,0,1); best=np.minimum(best,np.linalg.norm(p-(a+np.outer(t,d)),axis=1))
    return best
def masque_joues(P):
    x,y,z=P[:,0],P[:,1],P[:,2]; ax=np.abs(x)
    w=_ss(-0.015,-0.05,y)*_ss(1.575,1.592,z)*_ss(1.672,1.662,z)
    nez=_ss(0.026,0.018,ax)*_ss(1.630,1.640,z); bou=_ss(0.036,0.028,ax)*_ss(1.602,1.608,z)*_ss(1.645,1.638,z); ore=_ss(0.066,0.074,ax)*_ss(-0.075,-0.06,y)
    oeil=_ss(1.656,1.664,z)*_ss(0.058,0.050,ax)
    return w*(1-nez)*(1-bou)*(1-ore)*(1-oeil)
def nettoyer(it_joues=50,it_fiss=70):
    """Efface les anciens eclairs sculptes (repris ensuite d'apres le splash) et les plis d'etirement des joues et de la machoire."""
    o,P=niveau3(); F=json.load(open(W6+r"\fissures.json")); L=[forme_b(np.array(pts,float)) for nm,pts,wd in F]
    d=dist_polys(P,L); wf=np.exp(-(d/0.0075)**2); wf=np.where(P[:,0]>-0.004,wf,0)
    P=lisser(P,wf,it_fiss); P=lisser(P,masque_joues(P),it_joues); reshape(P); return True
ETAPES['nettoyer']=nettoyer

# ----------------------------------------------------------------- report du splash sur le modele (camera calee) : traces des eclairs et de la frontiere
def deproj(pts240):
    """Points du recadrage du splash (240x240) -> points 3D sur le sculpt, par lancer de rayon depuis la camera calee."""
    d=dict(CAMS['splash']); cam=cam_set(res=(512,512),**d); bpy.context.view_layer.update(); o=bpy.data.objects['TETE6']; dg=bpy.context.evaluated_depsgraph_get(); bv=BVHTree.FromObject(o,dg)
    M=cam.matrix_world; S=cam.data.ortho_scale; out=[]
    for (u,v) in pts240:
        lx=((u/240.0-0.5)+cam.data.shift_x)*S; ly=((0.5-v/240.0)+cam.data.shift_y)*S; a=M@Vector((lx,ly,0)); dr=(M.to_3x3()@Vector((0,0,-1))).normalized(); h=bv.ray_cast(a,dr,10.0)
        out.append(tuple(round(c,4) for c in h[0]) if h[0] is not None else None)
    return out
SPL_FISS=[('joue',[(151,112),(154,117),(153,122),(158,128),(160,135),(159,141),(163,148),(166,156),(167,166)],1.0),
 ('joue_b',[(160,135),(166,134),(171,138)],0.5),('front',[(131,63),(134,70),(131,78),(136,84),(140,89)],0.7),('front_b',[(134,70),(141,68),(146,72)],0.4),
 ('tempe',[(150,103),(157,100),(163,96),(169,98)],0.5),('nez',[(140,117),(144,124),(142,131),(147,139)],0.45),('pommette',[(147,108),(152,113)],0.5),('machoire',[(159,141),(152,146),(149,153)],0.4)]
SPL_BORD=[(121,62),(119,75),(121,90),(124,100),(127,108),(129,118),(131,124),(134,131),(141,138),(140,148),(136,158),(131,166)]

def bouche_lo():
    """Bas-poly : les deux bords de l'ancienne fente de bouche sont soudes sur la ligne des levres sculptee, les triangles de bouchage degeneres disparaissent, la zone est recalee sur le haut-poly."""
    lo=bpy.data.objects['TETE6_LO']; hi=bpy.data.objects['TETE6_HI']; dg=bpy.context.evaluated_depsgraph_get(); bv=BVHTree.FromObject(hi,dg); M=MB; bm=bmesh.new(); bm.from_mesh(lo.data)
    inreg=lambda c: abs(c.x)<0.034 and abs(c.z-1.6235)<0.009 and c.y<-0.11
    tri=[f for f in bm.faces if len(f.verts)==3 and inreg(f.calc_center_median())]; vs=list({v for f in tri for v in f.verts}); n0=len(bm.faces)
    for v in vs:
        sl=v.co.x/M['W']; al=min(abs(sl),1.3); v.co.z=M['z0']-M['coin']*al**1.6-M['tub']*math.exp(-(sl/0.18)**2)-M['asym']*min(max(-sl,0),1.3)
        h=bv.ray_cast(Vector((v.co.x,-0.4,v.co.z)),Vector((0,1,0)),1.0)
        if h[0] is not None: v.co.y=h[0].y
    bmesh.ops.remove_doubles(bm,verts=vs,dist=0.0028)
    bmesh.ops.dissolve_degenerate(bm,edges=bm.edges[:],dist=0.0002)
    reg=[v for v in bm.verts if abs(v.co.x)<0.040 and 1.604<v.co.z<1.642 and v.co.y<-0.10]
    for v in reg:
        h=bv.find_nearest(v.co)
        if h[0] is not None and (h[0]-v.co).length<0.006: v.co=h[0]
    bm.normal_update(); bm.to_mesh(lo.data); n1=len(bm.faces); bm.free(); lo.data.update()
    for p_ in lo.data.polygons: p_.use_smooth=True
    return dict(soudes=len(vs),faces_avant=n0,faces_apres=n1,tris=sum(len(p_.vertices)-2 for p_ in lo.data.polygons))
def chaine_forme():
    """Sculpt v6b complet puis haut-poly, bas-poly, depliage, cuisson (a lancer par bg)."""
    r=refaire(etapes=('champs','nettoyer','bouche')); r['hi']=tete_hi(); r['fente']=mesurer_fente(); r['lo']=tete_lo(); r['bouche_lo']=bouche_lo(); r['uv']=tete_uv(); r['cuire']=cuire(); return r

def mesurer_fente():
    """Fente visible des paupieres sur le haut-poly (rayons de face contre le globe) : sert a peindre cils, cernes et pli au bon endroit."""
    hi=bpy.data.objects['TETE6_HI']; dg=bpy.context.evaluated_depsgraph_get(); bv=BVHTree.FromObject(hi,dg); R=0.0130; cy=-0.1172; ex=0.0316; ez=1.6782; out={}; rep={}
    for sx,nm in ((1,'L'),(-1,'R')):
        xs=np.arange(0.014,0.052,0.001); top=[]; bot=[]
        for x in xs:
            zz=[]
            for z in np.arange(ez-0.013,ez+0.013,0.0002):
                r2=R*R-(x-ex)**2-(z-ez)**2
                if r2<=0: continue
                h=bv.ray_cast(Vector((sx*x,-0.4,z)),Vector((0,1,0)),1.0)
                if h[0] is None or h[0].y>cy-math.sqrt(r2): zz.append(float(z))
            top.append(max(zz) if zz else None); bot.append(min(zz) if zz else None)
        out[nm]=dict(x=[round(float(v),4) for v in xs],top=top,bot=bot); rep[nm]=round(max((t-b) for t,b in zip(top,bot) if t is not None)*1000,1)
    json.dump(out,open(W6+r"\fente.json",'w')); return rep
