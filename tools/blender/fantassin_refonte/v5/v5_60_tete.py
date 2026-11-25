# ================================================================= v5 : tete (visage, yeux modeles), cheveux en couches, sangles
GAZE=(0.0,-1.0,-0.10)
def visage(P):
    """v5 — retouches du visage dans les coordonnees d'origine : machoire en V marquee (planche), menton etroit, arcade basse et froncee,
    paupiere superieure abaissee (regard blase), commissures tombantes."""
    P=np.array(P,dtype=float).copy(); x,y,z=P[:,0].copy(),P[:,1].copy(),P[:,2].copy(); head=(z>1.50)&(np.abs(x)<0.12); ax=np.abs(x)
    ex,ey,ez,er=EYE0
    # angle de machoire un peu plus large, joues creusees, menton resserre
    w=_ss(1.615,1.580,z)*_ss(1.540,1.562,z)*_ss(0.02,-0.05,y)*head; x=x*(1+0.045*w*_ss(0.03,0.06,ax))
    wj=np.exp(-((z-1.612)/0.016)**2)*np.exp(-((ax-0.052)/0.014)**2)*_ss(-0.09,-0.13,y)*head; y=y+0.0022*wj
    wc=_ss(1.585,1.556,z)*_ss(-0.10,-0.14,y)*head; x=x*(1-0.06*wc); z=z-0.003*wc; y=y-0.002*wc
    # arcade : plus basse et plus en avant vers le nez
    wb=np.exp(-((z-(ez+0.016))/0.007)**2)*_ss(0.075,0.045,ax)*_ss(-0.10,-0.13,y)*head
    y=y-0.0030*wb; z=z-0.0030*wb*_ss(0.045,0.008,ax)-0.0010*wb
    # paupiere superieure abaissee, sans traverser le globe
    for sx in (1,-1):
        dx=x-sx*ex; dy=y-ey; dz=z-ez; d=np.sqrt(dx*dx+dy*dy+dz*dz)
        wl=_ss(er*1.9,er*1.15,d)*_ss(0.0,er*0.35,dz)*(dy<0)*head
        z=z-0.0006*wl; dz=z-ez; d=np.sqrt(dx*dx+dy*dy+dz*dz); need=er+0.0007; k=np.where((wl>0.02)&(d<need),need/np.maximum(d,1e-6),1.0)
        x=sx*ex+dx*k; y=ey+dy*k; z=ez+dz*k
    # commissures tombantes
    wm=np.exp(-((ax-0.026)/0.008)**2)*np.exp(-((z-1.592)/0.007)**2)*_ss(-0.12,-0.15,y)*head; z=z-0.0018*wm
    return np.c_[x,y,z]
def yeux5(nu=16,nv=10):
    """Globes modeles : sphere orientee selon le regard, cornee bombee. Remplace les maillages OEIL_L/R et leur sauvegarde d'origine."""
    ex,ey,ez,er=EYE0; out=0
    for sd,sx in (('L',1),('R',-1)):
        fw=Vector((GAZE[0]*sx,GAZE[1],GAZE[2])).normalized(); cen=Vector((sx*ex,ey,ez))
        bm=bmesh.new(); bmesh.ops.create_uvsphere(bm,u_segments=nu,v_segments=nv,radius=er)
        R_=Vector((0,0,1)).rotation_difference(fw).to_matrix()
        for v in bm.verts:
            a=math.acos(max(-1,min(1,v.co.normalized().z))); ai=math.asin(0.46)*1.12
            if a<ai: v.co=v.co+Vector((0,0,1))*0.0011*math.cos(a/ai*math.pi/2)**2
            v.co=R_@v.co+cen
        o=obj('OEIL_'+sd); me=bpy.data.meshes.new('OEIL_'+sd); bm.to_mesh(me); bm.free(); old=o.data; o.data=me
        for p_ in me.polygons: p_.use_smooth=True
        if 'OEIL_%s_0'%sd in bpy.data.meshes: bpy.data.meshes.remove(bpy.data.meshes['OEIL_%s_0'%sd])
        m0=me.copy(); m0.name='OEIL_%s_0'%sd; m0.use_fake_user=True; out+=sum(len(p_.vertices)-2 for p_ in me.polygons)
    return out
_pp4=paint_params
def paint_params():
    d=_pp4(); d['eye']=EYE0; d['gaze']=GAZE; return d
def alleger_peau(ratio=0.30):
    o=obj('SKIN'); g=o.vertex_groups.new(name='_dec'); idx=[v.index for v in o.data.vertices if v.co.z>1.52 and (v.co.y>-0.045 or abs(v.co.x)>0.088)]
    g.add(idx,1.0,'REPLACE'); act(o); m=o.modifiers.new('dec','DECIMATE'); m.ratio=ratio; m.vertex_group='_dec'; m.use_collapse_triangulate=False
    bpy.ops.object.modifier_apply(modifier='dec'); o.vertex_groups.remove(o.vertex_groups['_dec'])
    g=o.vertex_groups.new(name='_dec'); idx2=[v.index for v in o.data.vertices if v.co.z<1.0 and abs(v.co.x)>0.33]; g.add(idx2,1.0,'REPLACE'); act(o)
    m=o.modifiers.new('dec','DECIMATE'); m.ratio=0.80; m.vertex_group='_dec'; m.use_collapse_triangulate=False; bpy.ops.object.modifier_apply(modifier='dec'); o.vertex_groups.remove(o.vertex_groups['_dec'])
    return len(idx)
_build4=build4
def build4():
    if len(obj('OEIL_L').data.polygons)!=16*10-0 and True:
        pass
    restore_ok=True
    try:
        if len(bpy.data.meshes['OEIL_L_0'].vertices)!=len(obj('OEIL_L').data.vertices) or not obj('OEIL_L').get('v5'):
            yeux5(); obj('OEIL_L')['v5']=1
    except KeyError:
        yeux5(); obj('OEIL_L')['v5']=1
    return _build4()
# ----------------------------------------------------------------- cheveux v5 : 4 couches de meches fines, courbees, pointes relevees
HAIR5=dict(seed=7,layers=[ # nb, largeur (m), longueur (m), soulevement, relevé de pointe, ecart au crane (m), cellules d'atlas
    dict(n=100,w=(0.026,0.034),L=(0.060,0.080),lift=0.10,flick=0.20,off=0.003,cells=(0,1)),
    dict(n=125,w=(0.021,0.030),L=(0.080,0.110),lift=0.30,flick=0.35,off=0.009,cells=(0,1)),
    dict(n=115,w=(0.016,0.024),L=(0.090,0.130),lift=0.55,flick=0.50,off=0.016,cells=(1,2)),
    dict(n=70, w=(0.009,0.014),L=(0.060,0.100),lift=0.70,flick=0.80,off=0.020,cells=(2,3))])
def hair_guides5():
    import random
    H=HAIR5; random.seed(H['seed']); cap,hc,co=_scalp(); bv=bvh_of([cap,obj('SKIN')]); top=float(co[:,2].max()); crown=Vector((0.010,hc.y+0.045,top)); g=Vector((0,0,-1)); up=Vector((0,0,1))
    cand=[(p_.center.copy(),p_.normal.copy()) for p_ in cap.data.polygons if p_.normal.dot(p_.center-hc)>0 and p_.area>1e-6]
    P=np.array([c[0][:] for c in cand]); zf=lambda p:(p.z-hc.z)/(top-hc.z); out=[]
    def fps(n,start):
        d=np.full(len(cand),1e9); sel=[start%len(cand)]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    T=[0.0,0.30,0.58,0.82,1.0]; NS=14
    for li,Ld in enumerate(H['layers']):
        for i in fps(Ld['n'],li*37+5):
            p,n=cand[i]; rad=p-crown; rad=rad-n*rad.dot(n); rad=rad.normalized() if rad.length>0.012 else Vector((random.uniform(-1,1),random.uniform(-1,0.3),0)).normalized()
            d=(Matrix.Rotation(math.radians(22+random.uniform(-11,11)),3,n)@rad).normalized()
            L=random.uniform(*Ld['L']); w=random.uniform(*Ld['w']); lift=Ld['lift']*random.uniform(0.7,1.3); flick=Ld['flick']*random.uniform(0.5,1.4); grav=0.45
            front=p.y<hc.y-0.040 and zf(p)>0.30; side=abs(p.x)>0.040 and zf(p)<=0.62 and not front; back=p.y>hc.y+0.015 and zf(p)<=0.62
            if front:
                if p.x<0.018: d=Vector((-0.60+random.uniform(-0.25,0.25),-0.65,-0.30)); grav=1.5; L=random.uniform(0.060,0.082); flick*=0.4; lift*=1.2      # frange qui tombe sur le front, cote sain
                else: d=Vector((0.55+random.uniform(-0.2,0.2),-0.35,0.55)); grav=0.15; lift*=1.2; flick*=1.2                      # cote consume : degage, vers le haut
                d=(d-n*d.dot(n)*0.7).normalized()
            elif side: grav=0.75; flick*=1.35
            elif back: grav=0.90; flick*=0.9; L*=0.9
            else: grav=0.40; lift*=1.0
            L*=0.50+0.50*min(1.0,max(0.0,zf(p)+0.25))        # les rangs du bas sont plus courts (nuque, tempes)
            ho=Vector((p.x-hc.x,p.y-hc.y,0)); ho=ho.normalized() if ho.length>1e-4 else Vector((0,-1,0)); fv=(ho*0.85+up*0.75).normalized()
            cur=p-n*0.003; path=[cur.copy()]; dd=(d+n*lift*0.9).normalized(); st=L/NS
            for k in range(1,NS+1):
                u=k/NS; fl=flick*max(0.0,(u-0.58)/0.42)**1.4
                jit=Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))*0.04
                dd=(dd*1.25+d*0.25*(1-u)+g*grav*0.115*(1-0.7*max(0,u-0.6))+fv*fl*0.60+jit).normalized(); cur=cur+dd*st
                hit=bv.find_nearest(cur)
                if hit[0] is not None:
                    hn=hit[1] if hit[1].dot(hit[0]-hc)>0 else -hit[1]; sd=(cur-hit[0]).dot(hn); need=0.004+Ld['off']*min(1.0,u*2.5)
                    if sd<need: cur=cur+hn*(need-sd); dd=(dd-hn*min(0.0,dd.dot(hn))).normalized()
                path.append(cur.copy())
            pts=[]
            for t in T:
                f_=t*NS; a=int(min(NS-1,math.floor(f_))); pts.append(path[a].lerp(path[a+1],f_-a))
            out.append(dict(pts=pts,n=n.copy(),w=w,kind='L%d'%li,cell=random.choice(Ld['cells'])))
    return out
def hair_cards5(G,cells=4):
    cap,hc,co=_scalp(); bm=bmesh.new(); uvl=bm.loops.layers.uv.new('UVMap'); import random; random.seed(3)
    for g_ in G:
        pts=g_['pts']; S=len(pts)-1; rows=[]; flip=random.random()<0.5; tw=random.uniform(-0.35,0.35)
        for i in range(S+1):
            u=i/S; t=(pts[min(i+1,S)]-pts[max(i-1,0)]).normalized(); o_=(pts[i]-hc); o_=(o_-t*o_.dot(t)); o_=o_.normalized() if o_.length>1e-4 else g_['n']
            sd=t.cross(o_).normalized(); sd=(Matrix.Rotation(tw*u,3,t)@sd)
            ww=g_['w']*0.5*(0.78+0.22*math.sin(min(1.0,u/0.45)*math.pi/2))*(1-0.45*max(0.0,u-0.6)/0.4)
            rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+sd*ww)])
        for i in range(S):
            f=bm.faces.new((rows[i][0],rows[i][1],rows[i+1][1],rows[i+1][0]))
            for l,(jj,ii) in zip(f.loops,((0,i),(1,i),(1,i+1),(0,i+1))):
                uu=1-jj if flip else jj; l[uvl].uv=((g_['cell']+0.03+0.94*uu)/cells,1.0-(0.012+0.976*[0.0,0.30,0.58,0.82,1.0][ii]))
    bm.normal_update(); o=new_obj('HAIRCARDS'); bm.to_mesh(o.data); bm.free()
    for p_ in o.data.polygons: p_.use_smooth=True
    return o,len(G)
def cheveux4(atlas=False):
    G=hair_guides5(); hair_curves(G); o,n=hair_cards5(G)
    if atlas or 'chr_fantassin_v5_cheveux' not in bpy.data.images: hair_atlas(name='chr_fantassin_v5_cheveux')
    attach_hair4(); return n,sum(len(p_.vertices)-2 for p_ in o.data.polygons)
# ----------------------------------------------------------------- sangles, boucles, plaques : sorties du tissu au repos
def depen_sangles(tol=0.001,marge=0.0015,maxmove=0.03):
    if not PROXY: proxy_build()
    f=obj('Fantassin'); me=f.data; reset_pose(); bv,_=proxy_bvh()
    pc=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['piece'].data.foreach_get('value',pc); vs=set()
    for p_,c in zip(me.polygons,pc):
        if MATS[c%100] in('cuir_brun','cuir_noir','laiton') : vs.update(p_.vertices)
    n=0; mx=0
    for it in range(3):
        k=0
        for i in vs:
            v=me.vertices[i]; pt,nr,fi,d=bv.find_nearest(v.co)
            if pt is None: continue
            sd=(v.co-pt).dot(nr)
            if sd<-tol and -sd<maxmove: v.co=pt+nr*marge; k+=1; mx=max(mx,-sd)
        n+=k
        if k==0: break
    me.update(); return n,round(mx*1000,1)
_construire4=construire
def construire():
    r=_construire4(); s=depen_sangles(); return r,s
