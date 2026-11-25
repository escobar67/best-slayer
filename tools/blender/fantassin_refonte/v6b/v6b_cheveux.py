
# ================= v6b : cheveux — meches courbes en S, section lenticulaire (ruban a 3 sommets bombe), pointe effilee, plus de meches fines
import bpy,bmesh,math,os,json,random
import numpy as np
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6b"
HB=dict(seed=11,crown=(-0.004,-0.010,1.790),hc=(0.0,-0.035,1.690),n_gros=84,fines=0.80,Kg=9,Kf=6,cells=4,w=(0.030,0.044))
def hairline(y): return float(np.interp(y,[-0.14,-0.11,-0.07,-0.03,0.01,0.05,0.10],[1.752,1.745,1.722,1.702,1.655,1.615,1.600]))
def _bez(C,K):
    C=[Vector(c) for c in C]; out=[]
    for i in range(K):
        t=i/(K-1); Q=C[:]
        while len(Q)>1: Q=[Q[j].lerp(Q[j+1],t) for j in range(len(Q)-1)]
        out.append(Q[0])
    return out
def meches_b(seed=None):
    """Lignes centrales : Bezier de degre 5 par zone, soulevees du crane, tombee en S et pointe en crochet (croissant) comme sur le splash."""
    rnd=random.Random(seed or HB['seed']); o=bpy.data.objects['TETE6_LO']; me=o.data; _bm=bmesh.new(); _bm.from_mesh(me); bv=BVHTree.FromBMesh(_bm)
    crown=Vector(HB['crown']); hc=Vector(HB['hc']); up=Vector((0,0,1)); U=lambda a,b: rnd.uniform(a,b)
    cand=[(p.center.copy(),p.normal.copy()) for p in me.polygons if p.center.z>hairline(p.center.y)+0.002 and p.normal.dot(p.center-hc)>0]
    P=np.array([c[0][:] for c in cand])
    def fps(n,start):
        d=np.full(len(cand),1e9); sel=[start%len(cand)]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    out=[]
    def tang(v,n):
        v=Vector(v); v=v-n*v.dot(n); return v.normalized() if v.length>1e-4 else n.orthogonal().normalized()
    def crochet(C,vers,h):
        d=(C[-1]-C[-2]); d=d.normalized() if d.length>1e-5 else Vector(vers).normalized(); return C+[C[-1]+(d*0.35+Vector(vers).normalized()*0.9)*h]
    for i in fps(HB['n_gros'],11):
        p,n=cand[i]; sx=1 if p.x>=0 else -1; w=U(*HB['w']); off=0.004
        if p.y<-0.060 and p.z>1.722 and p.x<0.020:
            T=Vector((p.x*0.60-0.030+U(-0.012,0.010),-0.153+U(-0.006,0.004),1.705+U(-0.008,0.012)))
            C=[p,p+n*U(0.022,0.034)+Vector((0,-0.016,0.012)),p.lerp(T,0.55)+Vector((-0.002,-0.034,0.020)),T+Vector((0.010,-0.006,0.008)),T+Vector((-0.010+U(-0.004,0.004),-0.004,-0.002))]
            C=crochet(C,(-1.0,-0.1,0.9),U(0.016,0.026)); kind='frange'; w*=0.85; off=0.007
        elif p.y<-0.060 and p.z>1.722:
            T=p+Vector((0.022+U(0,0.020),-0.040+U(-0.010,0.008),-(p.z-1.722)+U(-0.006,0.006)))
            C=[p,p+n*U(0.022,0.032)+Vector((0,-0.014,0.012)),p.lerp(T,0.5)+Vector((0.004,-0.026,0.020)),T+Vector((-0.004,-0.004,0.006)),T+Vector((0.012+U(0,0.008),0.002,0.002))]
            C=crochet(C,(1.0,0.0,1.0),U(0.018,0.028)); kind='devant'; off=0.007
        elif p.z<1.745 and abs(p.x)>0.045 and p.y<0.03:
            L=U(0.070,0.105); fw=U(-0.030,-0.012) if p.y<-0.035 else U(-0.012,0.008); C3=p+Vector((sx*0.014,fw*1.4,-L*0.90))
            C=[p,p+n*U(0.022,0.034),p+n*0.028+Vector((sx*0.016,fw,-L*0.45)),C3,C3+Vector((sx*U(0.020,0.034),U(-0.008,0.008),U(-0.004,0.010)))]
            C=crochet(C,(sx*1.0,0.0,1.0),U(0.020,0.034)); kind='cote'; off=0.005
        elif p.y>=0.03 and p.z<1.735:
            L=U(0.070,0.110); nh=Vector((n.x,n.y,0)); nh=nh.normalized() if nh.length>0.01 else Vector((0,1,0)); C3=p+nh*0.014+Vector((U(-0.008,0.008),0,-L*0.92))
            C=[p,p+n*U(0.020,0.030),p+nh*0.026+Vector((0,0,-L*0.45)),C3,C3+nh*U(0.016,0.030)+Vector((U(-0.014,0.014),0,U(-0.004,0.008)))]
            C=crochet(C,(nh.x,nh.y,1.0),U(0.018,0.030)); kind='nuque'; off=0.005
        else:
            rt=tang(p-crown,n); sw=tang(Vector((-1,-0.25,0)),n); k=min(1.0,max(0.0,(-p.x)/0.04)); k=max(k,min(1.0,max(0.0,(p.y-0.0)/0.04)))
            f=(sw.lerp(rt,k)); f=tang(Matrix.Rotation(math.radians(U(-24,24)),3,n)@f,n); L=U(0.075,0.115); lift=U(0.030,0.050)*(0.45 if (p.y>0.025 or (p-crown).length<0.035) else 1.0)
            C3=p+f*L*0.90+n*lift*0.35-up*L*0.22
            C=[p,p+n*lift+f*0.010,p+n*lift*1.10+f*L*0.48,C3,C3+f*0.016+up*U(0.004,0.014)]
            C=crochet(C,(f.x*0.5,f.y*0.5,1.0),U(0.014,0.024)); kind='dessus'; off=0.010
        out.append(dict(C=C,w=w,kind=kind,n=n.copy(),off=off,gros=True))
    for (p0,T,fl,w_) in (((-0.004,-0.118,1.752),(-0.022,-0.152,1.674),(-0.012,-0.002,0.006),0.026),((0.004,-0.122,1.750),(-0.004,-0.157,1.692),(-0.010,-0.002,0.006),0.024),((-0.030,-0.110,1.750),(-0.044,-0.146,1.694),(-0.012,0.0,0.008),0.028),
                         ((0.022,-0.116,1.752),(0.026,-0.152,1.712),(0.012,0.0,0.012),0.030),((0.040,-0.104,1.750),(0.050,-0.138,1.708),(0.014,0.004,0.014),0.030),((0.012,-0.120,1.752),(0.012,-0.154,1.718),(0.010,0.0,0.010),0.028),
                         ((-0.060,-0.078,1.730),(-0.068,-0.118,1.692),(-0.014,0.002,0.010),0.030),((-0.068,-0.055,1.722),(-0.076,-0.098,1.676),(-0.016,0.004,0.008),0.030),((0.060,-0.078,1.730),(0.068,-0.118,1.694),(0.014,0.002,0.010),0.030),((0.068,-0.055,1.722),(0.076,-0.098,1.678),(0.016,0.004,0.008),0.030)):
        p=Vector(p0); h=bv.find_nearest(p); p=h[0]; n=h[1] if h[1].dot(h[0]-hc)>0 else -h[1]; T=Vector(T)
        C=[p,p+n*0.028+Vector((0,-0.016,0.012)),p.lerp(T,0.5)+Vector((0.0,-0.032,0.016)),T+Vector((0.004,-0.006,0.010)),T,T+Vector(fl)]
        out.append(dict(C=C,w=w_,kind='frange' if T.x<0.01 else 'devant',n=n,off=0.007,gros=True))
    ng=len(out); nf=int(round(ng*HB['fines']))
    for j in range(nf):
        a=out[(j*7)%ng]; C=[c.copy() for c in a['C']]; sd=Vector((U(-1,1),U(-1,1),U(-0.4,0.4))).normalized()
        for k in range(1,6): C[k]=C[k]+sd*(0.004+0.005*k/5)*U(0.6,1.4)+a['n']*0.0022*k
        C[5]=C[5]+Vector((U(-0.006,0.006),U(-0.006,0.006),U(0.0,0.008))); C[0]=C[0]+sd*0.005
        out.append(dict(C=C,w=U(0.010,0.017),kind=a['kind'],n=a['n'],off=a['off']+0.004,gros=False))
    for g in out:
        K=HB['Kg'] if g['gros'] else HB['Kf']; pts=_bez(g['C'],K)
        for it in range(2):
            for k in range(K):
                u=k/(K-1); h=bv.find_nearest(pts[k])
                if h[0] is None: continue
                hn=h[1] if h[1].dot(h[0]-hc)>0 else -h[1]; sdist=(pts[k]-h[0]).dot(hn); need=0.0025+g['off']*min(1.0,u*3.0)
                if k==0: pts[k]=h[0]-hn*0.002
                elif sdist<need: pts[k]=pts[k]+hn*(need-sdist)
        g['pts']=pts
    return out
def courbes_natives_b(G,name='HAIR6B'):
    """Les lignes centrales restent disponibles en objet Courbes de cheveux natif (retouche a la main possible dans Blender)."""
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    hc_=bpy.data.hair_curves.new(name); hc_.add_curves([len(g['pts']) for g in G]); pos=np.array([p[:] for g in G for p in g['pts']],dtype=np.float32); hc_.attributes['position'].data.foreach_set('vector',pos.ravel())
    o=bpy.data.objects.new(name,hc_); bpy.context.scene.collection.objects.link(o); o.hide_render=True; o.hide_viewport=True; return len(G)
def cartes_b(G,name='Cheveux6b'):
    rnd=random.Random(3); hc=Vector(HB['hc']); bm=bmesh.new(); uvl=bm.loops.layers.uv.new('UVMap'); cells=HB['cells']
    order=dict(nuque=0,cote=1,dessus=2,devant=3,frange=4)
    for g in sorted(G,key=lambda g_:(order[g_['kind']],not g_['gros'])):
        pts=g['pts']; K=len(pts); S=K-1; rows=[]; flip=rnd.random()<0.5; tw=rnd.uniform(-0.6,0.6); col=rnd.choice((0,1)) if g['gros'] else rnd.choice((2,3)); nw=3 if g['gros'] else 2
        def uvof(jj,ii):
            uu=jj/(nw-1); uu=1-uu if flip else uu; return ((col+0.03+0.94*uu)/cells,1.0-(0.01+0.98*ii/S))
        for i in range(K):
            u=i/S; t=(pts[min(i+1,S)]-pts[max(i-1,0)]).normalized(); o_=(pts[i]-hc); o_=o_-t*o_.dot(t); o_=o_.normalized() if o_.length>1e-4 else g['n']
            sd=(Matrix.Rotation(tw*u,3,t)@t.cross(o_).normalized()); ww=g['w']*0.5*(0.60+0.40*math.sin(min(1.0,u/0.25)*math.pi/2))*min(1.0,max(0.0,(1-u)/0.50))**0.80
            if i==S: rows.append([bm.verts.new(pts[i])])
            elif nw==3: rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+o_*ww*0.50),bm.verts.new(pts[i]+sd*ww)])
            else: rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+sd*ww)])
        for i in range(S-1):
            for j in range(nw-1):
                f=bm.faces.new((rows[i][j],rows[i][j+1],rows[i+1][j+1],rows[i+1][j])); f.smooth=True
                for l,(jj,ii) in zip(f.loops,((j,i),(j+1,i),(j+1,i+1),(j,i+1))): l[uvl].uv=uvof(jj,ii)
        for j in range(nw-1):
            f=bm.faces.new((rows[S-1][j],rows[S-1][j+1],rows[S][0])); f.smooth=True
            for l,(jj,ii) in zip(f.loops,((j,S-1),(j+1,S-1),(j+0.5,S))): l[uvl].uv=uvof(jj,ii)
    bm.normal_update()
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o)
    return o,sum(len(p.vertices)-2 for p in me.polygons)
def _n1(x,seed,n=64):
    r=np.random.RandomState(seed).rand(n+1); x=np.mod(x,1.0)*n; i=np.floor(x).astype(int); f=x-i; f=f*f*(3-2*f); return r[i]*(1-f)+r[np.minimum(i+1,n)]*f
def atlas_b(name='chr_fantassin_v6b_cheveux',res=1024):
    """Texture des meches peinte en numpy : brins le long de la meche, reflet, liseré clair vers la pointe, alpha doux aux bords."""
    cells=HB['cells']; cw=res//cells; A=np.zeros((res,res,4),dtype=np.float32); sst=lambda a,b,x: (lambda t:t*t*(3-2*t))(np.clip((x-a)/(b-a),0,1))
    vt=(np.arange(res)+0.5)/res; uu=(np.arange(cw)+0.5)/cw; V,Uu=np.meshgrid(vt,uu,indexing='ij')
    for c in range(cells):
        drift=0.05*(_n1(V*0.9,10+c,16)-0.5); s1=_n1((Uu+drift)*0.50+0.1,20+c,40); s2=_n1((Uu+drift*1.6)*0.9+0.03*V,30+c,64); s3=_n1(Uu*0.97+0.01,40+c,64)
        lum=0.30+0.45*s1+0.35*(s2-0.5); e=np.abs(2*Uu-1)
        refl=np.exp(-((Uu-0.42-drift)/0.24)**2)*np.exp(-((V-0.34)/0.20)**2)+0.6*np.exp(-((Uu-0.55-drift)/0.20)**2)*np.exp(-((V-0.70)/0.14)**2)
        rgb=np.array([0.085,0.055,0.058])[None,None,:]*(0.55+0.9*lum[...,None])+np.array([0.16,0.10,0.105])[None,None,:]*(lum[...,None]**2)*0.6
        rgb=rgb+np.array([0.22,0.14,0.15])[None,None,:]*(refl*(0.35+0.65*s2))[...,None]*0.6
        rim=sst(0.72,1.0,e)*sst(0.35,0.88,V)*0.9+sst(0.90,1.0,V)*0.6; rim=np.clip(rim,0,1)*(0.6+0.4*s3); rgb=rgb*(1-0.7*rim[...,None])+np.array([0.40,0.52,0.64])[None,None,:]*0.7*rim[...,None]
        rgb=rgb*0.62*(1-rim[...,None])+rgb*rim[...,None]
        rgb*=(0.62+0.38*sst(0.0,0.22,V))[...,None]
        al=sst(1.0,0.90,e)*sst(1.0,0.985,V); fente=sst(0.86,0.93,s3)*sst(0.60,0.90,V)*(c>=2); al=al*(1-0.9*fente)
        A[:,c*cw:(c+1)*cw,:3]=np.clip(rgb,0,1); A[:,c*cw:(c+1)*cw,3]=al
    im=bpy.data.images.get(name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(name,res,res,alpha=True); im.alpha_mode='STRAIGHT'; im.pixels.foreach_set(A[::-1].ravel()); im.filepath_raw=W6+"\\livraison\\"+name+".png"; im.file_format='PNG'; im.save(); return round(float(A[...,3].mean()),3)
def materiau_cheveux_b(name='chr_fantassin_v6b_cheveux'):
    im=bpy.data.images.get(name) or bpy.data.images.load(W6+"\\livraison\\"+name+".png"); mat=bpy.data.materials.get('Cheveux6b') or bpy.data.materials.new('Cheveux6b'); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0]); t=nt.nodes.new('ShaderNodeTexImage'); t.image=im
    nt.links.new(t.outputs['Color'],b.inputs['Base Color']); nt.links.new(t.outputs['Alpha'],b.inputs['Alpha']); b.inputs['Roughness'].default_value=0.72; b.inputs['Specular IOR Level'].default_value=0.10
    mat.use_backface_culling=False
    try: mat.surface_render_method='DITHERED'
    except Exception: mat.blend_method='HASHED'
    return mat
def cheveux6b(faire_atlas=True):
    G=meches_b(); nat=courbes_natives_b(G); o,tr=cartes_b(G); at=atlas_b() if faire_atlas else None
    o.data.materials.clear(); o.data.materials.append(materiau_cheveux_b())
    import collections; json.dump(dict(meches=len(G),tris=tr),open(W6+r"\cheveux_stats.json",'w'))
    return dict(meches=len(G),gros=sum(1 for g in G if g['gros']),zones=dict(collections.Counter(g['kind'] for g in G)),tris=tr,alpha_moyen=at)
