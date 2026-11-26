# ================================================================= v4 : corps, visage, bottes
WP.update(head_x=1.0,head=0.86,boot=1.0,shoulder=0.005,leg_deg=5.0)
EYE0=(0.0367,-0.1354,1.6665,0.0134)      # oeil gauche dans les coordonnees d'origine
def visage(P):
    """Retouches du visage (coordonnees d'origine) : machoire plus carree, menton, arcade plus lourde (regard blase)."""
    P=np.array(P,dtype=float).copy(); x,y,z=P[:,0].copy(),P[:,1].copy(),P[:,2].copy(); head=(z>1.50)&(np.abs(x)<0.12)
    w=_ss(1.625,1.585,z)*_ss(1.535,1.56,z)*_ss(0.03,-0.04,y)*head
    x=x*(1+0.065*w*_ss(0.02,0.05,np.abs(x)))
    wc=_ss(1.59,1.56,z)*_ss(-0.10,-0.14,y)*head
    x=x*(1+0.12*wc*_ss(0.004,0.02,np.abs(x))); z=z-0.004*wc; y=y-0.003*wc
    ex,ey,ez,er=EYE0
    wb=np.exp(-((z-(ez+0.017))/0.007)**2)*_ss(0.075,0.05,np.abs(x))*_ss(-0.10,-0.13,y)*head
    y=y-0.0025*wb; z=z-0.002*wb*_ss(0.0,0.03,np.abs(x))
    return np.c_[x,y,z]
def appliquer_visage():
    for n in ('CORPS','CORPS_HI'):
        me=obj(n).data; co=np.zeros(len(me.vertices)*3); me.vertices.foreach_get('co',co); me.vertices.foreach_set('co',visage(co.reshape(-1,3)).ravel()); me.update()

_bottes3=bottes
def bottes():
    _bottes3(); bottes4()
BOTTE_KX=-0.35      # la planche ne permet pas d'elargir de face : la masse vient de la profondeur, de la semelle et de la coque
def bottes4():
    """Bottes plus massives : tige et pied elargis, semelle epaisse a crampons, coque de bout, sangles epaisses."""
    A=np.array([0.181,0.058]); heel=Vector((0.182,0.111,0)); toe=Vector((0.234,-0.142,0)); ax=(toe-heel).normalized()
    def grow(o,k_low,k_high,kx=0.92):
        me=o.data; sx=1 if o.name.endswith('_L') else -1
        for v in me.vertices:
            k=k_low+(k_high-k_low)*min(1.0,max(0.0,(v.co.z-0.05)/0.30)); c=np.interp(v.co.z,[0.085,0.488],[0.181,0.146]),np.interp(v.co.z,[0.085,0.488],[0.058,0.020])
            v.co.x=sx*(c[0]+(sx*v.co.x-c[0])*(1+(k-1)*BOTTE_KX)); v.co.y=c[1]+(v.co.y-c[1])*k
        me.update()
    for sd in ('L','R'):
        grow(obj('BOTTE_'+sd),1.16,1.10)
        for n in ('BOTTE_REVERS_','BOTTE_SANGLE_','BOTTE_SANGLE2_'): grow(obj(n+sd),1.19,1.14)
    # semelle a crampons, refaite sur l'empreinte de la botte elargie
    for sd,sx in (('L',1),('R',-1)):
        b=obj('BOTTE_'+sd); low=[Vector((v.co.x,v.co.y)) for v in b.data.vertices if v.co.z<0.07]
        idx=_geo.convex_hull_2d(low); H=[low[i] for i in idx]; c=sum(H,Vector((0,0)))/len(H); N=28; out=[]
        for k in range(N):
            a=2*math.pi*k/N; d=Vector((math.cos(a),math.sin(a))); best=0
            for i in range(len(H)):
                p1=H[i]-c; p2=H[(i+1)%len(H)]-c; e=p2-p1; den=d.x*e.y-d.y*e.x
                if abs(den)<1e-12: continue
                t=(p1.x*e.y-p1.y*e.x)/den; s_=(p1.x*d.y-p1.y*d.x)/den
                if t>0 and -1e-6<=s_<=1+1e-6: best=max(best,t)
            out.append((d,best))
        bm=bmesh.new(); ymax=max((c+d*r).y for d,r in out)
        def lvl(extra,z,lug):
            r_=[]
            for k,(d,r) in enumerate(out):
                p=c+d*(r+extra-(0.007 if (lug and (k//2)%2==0) else 0.0))
                back=max(0.0,min(1.0,(p.y-(ymax-0.085))/0.06)); zz=z+(0.020*back*back*(3-2*back) if z>0.03 else 0)
                r_.append(bm.verts.new((p.x,p.y,zz)))
            return r_
        L=[lvl(0.004,0.0,True),lvl(0.010,0.003,True),lvl(0.010,0.024,True),lvl(0.012,0.027,False),lvl(0.012,0.046,False),lvl(0.004,0.052,False)]
        for a_,b_ in zip(L[:-1],L[1:]):
            for k in range(N): j=(k+1)%N; bm.faces.new((a_[k],a_[j],b_[j],b_[k]))
        ct=bm.verts.new((c.x,c.y,0.046)); cb=bm.verts.new((c.x,c.y,0.0))
        for k in range(N): j=(k+1)%N; bm.faces.new((L[-1][k],L[-1][j],ct)); bm.faces.new((L[0][j],L[0][k],cb))
        bmesh.ops.recalc_face_normals(bm,faces=bm.faces)
        so=new_obj('SEMELLE_'+sd); bm.to_mesh(so.data); bm.free()
        # coque de bout : faces de l'avant du pied, ecartees de 7 mm, avec retour
        bm=bmesh.new(); bm.from_mesh(b.data); bm.normal_update(); axs=Vector((ax.x*sx,ax.y,0)); A3=Vector((0.181*sx,0.058,0.085))
        keep=[f for f in bm.faces if (f.calc_center_median()-A3).dot(axs)>0.125 and f.calc_center_median().z<0.15]
        bmesh.ops.delete(bm,geom=[f for f in bm.faces if f not in keep],context='FACES'); bm.normal_update()
        base={v:(v.co.copy(),v.normal.copy()) for v in bm.verts}
        for v in bm.verts: v.co=v.co+v.normal*0.008
        r=bmesh.ops.extrude_edge_only(bm,edges=[e for e in bm.edges if e.is_boundary])
        for nv in [g for g in r['geom'] if isinstance(g,bmesh.types.BMVert)]:
            s_=[e.other_vert(nv) for e in nv.link_edges if e.other_vert(nv) in base]
            if s_: nv.co=base[s_[0]][0]-base[s_[0]][1]*0.003
        bm.normal_update(); o=new_obj('BOTTE_COQUE_'+sd); bm.to_mesh(o.data); bm.free()
_mat_of3=mat_of
def mat_of(name):
    if name.startswith('BOTTE_COQUE'): return 'cuir_noir'
    if name.startswith(('DALLE','BLOC')): return 'pierre'
    return _mat_of3(name)
def alleger_peau(ratio=0.5):
    """Decime l'arriere de la tete, les oreilles et la nuque (caches par les cheveux)."""
    o=obj('SKIN'); g=o.vertex_groups.new(name='_dec'); idx=[v.index for v in o.data.vertices if v.co.z>1.52 and (v.co.y>-0.045 or abs(v.co.x)>0.088)]
    g.add(idx,1.0,'REPLACE'); act(o); m=o.modifiers.new('dec','DECIMATE'); m.ratio=ratio; m.vertex_group='_dec'; m.use_collapse_triangulate=False
    bpy.ops.object.modifier_apply(modifier='dec'); o.vertex_groups.remove(o.vertex_groups['_dec']); return len(idx)
def epauliere(): pass
def cape(): pass
def build4():
    """Corps complet (sans dalles ni cape, posees ensuite dans la pose de la planche)."""
    global WARP_ON
    backup0(); restore0(); appliquer_visage(); aisselles(); show_only(); obj('CORPS').hide_viewport=False; obj('CORPS_HI').hide_viewport=False
    WARP_ON=False; update_rig(); reset_pose()
    for o in list(bpy.data.objects):
        if o.name.startswith(('EPAULIERE','CAPE_','DALLE','BLOC','BOTTE_COQUE','HAIRCARDS','CHEVEUX_MECHES')): bpy.data.objects.remove(o)
    build_outfit(); cheveux(); nd=None; make_skin(); nd=alleger_peau()
    if 'CHEVEUX_MECHES' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['CHEVEUX_MECHES'])
    for o in pieces()+[obj('CORPS'),obj('CORPS_HI')]:
        if o.name in('OEIL_L','OEIL_R') and o.name+'_0' not in bpy.data.meshes:
            m=o.data.copy(); m.name=o.name+'_0'; m.use_fake_user=True
        warp_obj(o)
    WARP_ON=True; update_rig()
    f=assemble(); armes(); clean_weapons(); proxy_build(); return f
AISS=dict(d0=0.066,d1=0.10,t0=0.0,t1=0.10,u0=-0.035,u1=0.035)
RIGID_W={'SANGLE_BICEPS':{'mixamorig:RightArm':1.0},'BRASSARD_BLOC0':{'mixamorig:RightForeArm':1.0},'BRASSARD_BLOC1':{'mixamorig:RightForeArm':1.0},'BRASSARD_BLOC2':{'mixamorig:RightForeArm':1.0}}
def aisselles():
    """Aisselle nette : le dessous du bras suit le bras, le flanc reste au buste (plus de membrane bras en croix). Idempotent."""
    b=obj('CORPS'); me=b.data; me0=bpy.data.meshes['CORPS_0']; P=np.array([v.co[:] for v in me0.vertices]); n=len(P); out={}
    names=['Spine','Spine1','Spine2','Neck','LeftShoulder','RightShoulder','LeftArm','RightArm']
    if 'w0_Spine' not in me.attributes:
        W0={k:np.zeros(n) for k in names}; gi={b.vertex_groups['mixamorig:'+k].index:k for k in names}
        for v in me.vertices:
            for ge in v.groups:
                if ge.group in gi: W0[gi[ge.group]][v.index]=ge.weight
        for k in names: me.attributes.new('w0_'+k,'FLOAT','POINT').data.foreach_set('value',W0[k])
    W0={}
    for k in names:
        a=np.zeros(n); me.attributes['w0_'+k].data.foreach_get('value',a); W0[k]=a
    Wn={k:v.copy() for k,v in W0.items()}
    for s,sx in (('Left',1),('Right',-1)):
        T=['Spine','Spine1','Spine2','Neck',s+'Shoulder']; A=s+'Arm'; side=(P[:,0]*sx>0.02)
        ts=sum(W0[k] for k in T); tot=ts+W0[A]; f0=np.where(tot>1e-6,W0[A]/np.maximum(tot,1e-6),0)
        a=np.array([0.182*sx,0.005,1.428]); c=np.array([0.310*sx,0.001,1.148]); L=np.linalg.norm(c-a); d=(c-a)/L; q=P-a; t=q@d; dist=np.linalg.norm(q-np.outer(np.clip(t,0,L),d),axis=1)
        near=1-_ss(AISS['d0'],AISS['d1'],dist); zf=_ss(1.37,1.43,P[:,2])
        und=_ss(-0.01,0.03,q@np.array([-0.909*sx,0,-0.416]))      # dessous du bras (cote aisselle)
        fa=_ss(AISS['t0'],AISS['t1'],t)*(1-und)+_ss(AISS['u0'],AISS['u1'],t)*und
        f=near*np.maximum(f0,fa)+(1-near)*f0*zf
        f=np.where(side&(tot>1e-6)&(t<0.24),f,f0)
        Wn[A]=np.where(side,tot*f,Wn[A]); rest=tot*(1-f)
        for k in T:
            share=np.where(ts>1e-6,W0[k]/np.maximum(ts,1e-6),1.0 if k==s+'Shoulder' else 0.0)
            if k.endswith('Shoulder'): Wn[k]=np.where(side,rest*share,Wn[k])
            else: Wn[k]=np.where(side,rest*share,Wn[k]) if s=='Left' else np.where(side,rest*share,Wn[k])
        out[s]=int((np.abs(f-f0)>0.02).sum())
    for k in names:
        g=b.vertex_groups['mixamorig:'+k]; g.remove(list(range(n))); w=Wn[k]
        for i in np.where(w>1e-5)[0]: g.add([int(i)],float(w[i]),'REPLACE')
    return out
