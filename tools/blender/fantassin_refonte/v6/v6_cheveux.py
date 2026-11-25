
# ================= v6 : cheveux — grandes meches courbes (courbes de cheveux natives + noeuds natifs), cartes larges a la racine et fines aux pointes
import bpy,bmesh,math,os,json,random
import numpy as np
from mathutils import Vector,Matrix
from mathutils.bvhtree import BVHTree
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6"
HP=dict(seed=5,crown=(-0.008,-0.012,1.790),hc=(0.0,-0.035,1.690),n_gros=84,n_fin=18,K=9,cells=4)
def hairline(y): return float(np.interp(y,[-0.14,-0.11,-0.07,-0.03,0.01,0.05,0.10],[1.752,1.745,1.722,1.702,1.655,1.615,1.600]))
def _bez(C,K):
    C=[Vector(c) for c in C]; out=[]
    for i in range(K):
        t=i/(K-1); Q=C[:]
        while len(Q)>1: Q=[Q[j].lerp(Q[j+1],t) for j in range(len(Q)-1)]
        out.append(Q[0])
    return out
def meches(seed=None):
    """Lignes centrales des meches : Bezier de degre 4 par zone (frange, devant consume, dessus, cotes, nuque), sorties du crane."""
    rnd=random.Random(seed or HP['seed']); o=bpy.data.objects['TETE6_LO']; me=o.data; _bm=bmesh.new(); _bm.from_mesh(me); bv=BVHTree.FromBMesh(_bm)
    crown=Vector(HP['crown']); hc=Vector(HP['hc']); up=Vector((0,0,1))
    cand=[(p.center.copy(),p.normal.copy()) for p in me.polygons if p.center.z>hairline(p.center.y)+0.003 and p.normal.dot(p.center-hc)>0]
    P=np.array([c[0][:] for c in cand])
    def fps(n,start):
        d=np.full(len(cand),1e9); sel=[start%len(cand)]
        for _ in range(n-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return sel
    U=lambda a,b: rnd.uniform(a,b); out=[]
    for i in fps(HP['n_gros'],11):
        p,n=cand[i]; sx=1 if p.x>=0 else -1; r=p-crown; rt=r-n*r.dot(n); rt=rt.normalized() if rt.length>0.01 else Vector((U(-1,1),U(-1,0.2),0)).normalized()
        rt=(Matrix.Rotation(math.radians(24+U(-10,10)),3,n)@rt).normalized(); w=U(0.034,0.050); off=0.004
        if p.y<-0.070 and p.z>1.730 and p.x<0.016:      # frange, cote sain et centre : retombe sur le front, balayee vers l'exterieur
            cen=abs(p.x+0.004)<0.012; T=Vector((p.x*0.55-0.028+U(-0.014,0.012),-0.150+U(-0.007,0.007),1.694+U(-0.010,0.012)))
            if cen: T=Vector((-0.010+U(-0.006,0.004),-0.157+U(-0.004,0.003),1.676+U(-0.006,0.008)))
            C=[p,p+n*U(0.022,0.034)+Vector((0,-0.018,0.012)),(p+T)*0.5+Vector((-0.010+U(-0.01,0.004),-0.034,0.012)),T+Vector((0.004,-0.006,0.012)),T+Vector((-0.010+U(-0.006,0.004),-0.004,-0.004))]
            kind='frange'; w*=1.05; off=0.006
        elif p.y<-0.070 and p.z>1.730:                   # devant, cote consume : degage le front, monte et part vers l'exterieur
            d=Vector((0.80+U(-0.15,0.2),-0.22+U(-0.15,0.15),0.26+U(-0.1,0.16))).normalized(); L=U(0.050,0.072)
            C=[p,p+n*U(0.018,0.026)+Vector((0,-0.014,0.008)),p+d*L*0.55+Vector((0,-0.012,0.006)),p+d*L*0.90+Vector((0.006,0,-0.022)),p+d*L+Vector((0.016+U(0,0.010),0.0,-0.006+U(0.006,0.024)))]
            kind='devant'; off=0.006
        elif p.z<1.735 and p.y<0.022 and abs(p.x)>0.045:   # cotes : tombent devant et derriere l'oreille, pointe relevee vers l'exterieur
            L=U(0.075,0.115); fw=-0.012 if p.y<-0.02 else 0.006
            C=[p,p+n*U(0.016,0.026)+Vector((0,0,-0.010)),p+Vector((sx*0.022,fw,-L*0.50))+n*0.016,p+Vector((sx*0.012,fw*1.5,-L*0.92)),p+Vector((sx*(0.040+U(0,0.020)),fw*1.5+U(-0.008,0.008),-L*0.80+U(0.010,0.030)))]
            kind='cote'
        elif p.y>=0.022 and p.z<1.730:                   # nuque : tombe, pointe relevee vers l'arriere
            L=U(0.075,0.120); nh=Vector((n.x,n.y,0)); nh=nh.normalized() if nh.length>0.01 else Vector((0,1,0))
            C=[p,p+n*U(0.016,0.026)+Vector((0,0,-0.008)),p+nh*0.020+Vector((0,0,-L*0.50)),p+nh*0.012+Vector((U(-0.008,0.008),0,-L*0.94)),p+nh*(0.042+U(0,0.018))+Vector((U(-0.016,0.016),0,-L*0.80+U(0.008,0.03)))]
            kind='nuque'
        else:                                            # dessus : se souleve, part en arc, pointe relevee
            L=U(0.090,0.125); lift=U(0.018,0.032)*(0.45 if (p-crown).length<0.045 else 1.0)
            C=[p,p+n*lift+rt*0.010,p+n*lift*0.8+rt*L*0.52-up*L*0.06,p+rt*L*0.90-up*L*0.34,p+rt*L*1.06+n*0.010+up*(0.014+U(0,0.022))-up*L*0.30]
            kind='dessus'; off=0.008
        out.append(dict(C=C,w=w,kind=kind,n=n.copy(),off=off,gros=True))
    # meches fines : filles decalees d'une grosse, au-dessus, pointe plus relevee
    for j in range(HP['n_fin']):
        a=out[rnd.randrange(HP['n_gros'])]; C=[c.copy() for c in a['C']]; sd=Vector((U(-1,1),U(-1,1),U(-0.4,0.4))).normalized()
        for k in range(1,5): C[k]=C[k]+sd*(0.006+0.006*k/4)*U(0.6,1.4)+a['n']*0.004*k
        C[4]=C[4]+Vector((U(-0.012,0.012),U(-0.012,0.012),U(0.0,0.016))); C[0]=C[0]+sd*0.006
        out.append(dict(C=C,w=U(0.009,0.016),kind=a['kind'],n=a['n'],off=a['off']+0.004,gros=False))
    K=HP['K']
    for g in out:
        pts=_bez(g['C'],K)
        for it in range(2):
            for k in range(K):
                u=k/(K-1); h=bv.find_nearest(pts[k])
                if h[0] is None: continue
                hn=h[1] if h[1].dot(h[0]-hc)>0 else -h[1]; sdist=(pts[k]-h[0]).dot(hn); need=0.0025+g['off']*min(1.0,u*3.0)
                if k==0: pts[k]=h[0]-hn*0.002
                elif sdist<need: pts[k]=pts[k]+hn*(need-sdist)
        g['pts']=pts
    return out
def courbes_natives(G,name='HAIR6'):
    """Les meches deviennent un objet Courbes de cheveux natif ; variation secondaire par les noeuds natifs (bruit, lissage du profil)."""
    for n in (name,name+'_GUIDES'):
        if n in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[n])
    K=HP['K']; hc_=bpy.data.hair_curves.new(name); hc_.add_curves([K]*len(G)); pos=np.array([p[:] for g in G for p in g['pts']],dtype=np.float32); hc_.attributes['position'].data.foreach_set('vector',pos.ravel())
    rad=np.array([g['w']*0.5*(1-0.9*(i/(K-1))) for g in G for i in range(K)],dtype=np.float32); (hc_.attributes.get('radius') or hc_.attributes.new('radius','FLOAT','POINT')).data.foreach_set('value',rad)
    o=bpy.data.objects.new(name,hc_); bpy.context.scene.collection.objects.link(o); hc_.surface=bpy.data.objects['TETE6_LO']; hc_.surface_uv_map='UVMap'
    ng=bpy.data.node_groups.get('fv6_hair') or bpy.data.node_groups.new('fv6_hair','GeometryNodeTree'); ng.nodes.clear(); ng.interface.clear()
    ng.interface.new_socket('Geometry',in_out='INPUT',socket_type='NodeSocketGeometry'); ng.interface.new_socket('Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
    gi=ng.nodes.new('NodeGroupInput'); go=ng.nodes.new('NodeGroupOutput'); prev=gi.outputs[0]
    for gname,vals in (('Hair Curves Noise',{'Factor':1.0,'Distance':0.0028,'Scale':2.2,'Shape':0.7,'Seed':7}),):
        n=ng.nodes.new('GeometryNodeGroup'); n.node_tree=bpy.data.node_groups[gname]; ng.links.new(prev,n.inputs[0])
        for k,v in vals.items():
            for s in n.inputs:
                if s.name==k and s.type!='GEOMETRY':
                    try: s.default_value=v
                    except Exception as e: print('gn?',gname,k,e)
                    break
        prev=n.outputs[0]
    ng.links.new(prev,go.inputs[0]); m=o.modifiers.new('fv6_hair','NODES'); m.node_group=ng
    dg=bpy.context.evaluated_depsgraph_get(); ev=o.evaluated_get(dg).data; n=len(ev.curves); q=np.zeros(len(ev.points)*3,dtype=np.float32); ev.attributes['position'].data.foreach_get('vector',q); q=q.reshape(-1,3)
    if len(q)==len(G)*K:
        d=np.linalg.norm(q-pos,axis=1)
        for i,g in enumerate(G): g['pts']=[Vector(q[i*K+k]) if k>0 else g['pts'][0] for k in range(K)]
        return n,round(float(d.mean())*1000,2),round(float(d.max())*1000,2)
    return n,None,None
def cartes(G,name='Cheveux6'):
    """Cartes : ruban creuse (3 sommets de large) pour les grosses meches, simple pour les fines ; large pres de la racine, en pointe au bout."""
    rnd=random.Random(3); hc=Vector(HP['hc']); bm=bmesh.new(); uvl=bm.loops.layers.uv.new('UVMap'); cells=HP['cells']; K=HP['K']
    order=dict(nuque=0,cote=1,dessus=2,devant=3,frange=4)
    for g in sorted(G,key=lambda g_:(order[g_['kind']],not g_['gros'])):
        pts=g['pts']; S=K-1; rows=[]; flip=rnd.random()<0.5; tw=rnd.uniform(-0.5,0.5); col=rnd.choice((0,1)) if g['gros'] else rnd.choice((2,3)); nw=3 if g['gros'] else 2
        for i in range(K):
            u=i/S; t=(pts[min(i+1,S)]-pts[max(i-1,0)]).normalized(); o_=(pts[i]-hc); o_=o_-t*o_.dot(t); o_=o_.normalized() if o_.length>1e-4 else g['n']
            sd=(Matrix.Rotation(tw*u,3,t)@t.cross(o_).normalized()); ww=g['w']*0.5*(0.50+0.50*math.sin(min(1.0,u/0.30)*math.pi/2))*max(0.035,(1-u**2.0))**0.85
            if nw==3: rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+o_*ww*0.46),bm.verts.new(pts[i]+sd*ww)])
            else: rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+sd*ww)])
        for i in range(S):
            for j in range(nw-1):
                f=bm.faces.new((rows[i][j],rows[i][j+1],rows[i+1][j+1],rows[i+1][j])); f.smooth=True
                for l,(jj,ii) in zip(f.loops,((j,i),(j+1,i),(j+1,i+1),(j,i+1))):
                    uu=jj/(nw-1); uu=1-uu if flip else uu; l[uvl].uv=((col+0.04+0.92*uu)/cells,1.0-(0.012+0.976*ii/S))
    bm.normal_update()
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    me=bpy.data.meshes.new(name); bm.to_mesh(me); bm.free(); o=bpy.data.objects.new(name,me); bpy.context.scene.collection.objects.link(o)
    return o,sum(len(p.vertices)-2 for p in me.polygons)
def atlas(name='chr_fantassin_v6_cheveux'):
    """Texture a brins rendue depuis des courbes de cheveux natives (fonction hair_atlas de la chaine v4/v5, noeuds natifs), puis mise en couleur : reflets et pointes eclaircies."""
    F={}; p=W6+r"\scripts\fv5.py"; F['__file__']=p; exec(compile(open(p,encoding='utf-8').read(),p,'exec'),F)
    r=F['hair_atlas'](name=name); im=bpy.data.images[name]; w,h=im.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(h,w,4)
    v=(np.arange(h)+0.5)/h; u=(np.arange(w)+0.5)/w; rgb=a[...,:3]; lum=rgb.mean(2,keepdims=True); rgb=rgb/np.maximum(lum,1e-4)*np.clip(lum*2.1,0,1)
    tint=np.array([0.150,0.088,0.076]); k=np.clip(lum/ max(float(lum.max()),1e-4),0,1); rgb=tint[None,None,:]*(0.40+0.95*k)
    band=np.exp(-((v-0.62)/0.10)**2)[:,None,None]*0.35+np.clip((0.30-v)/0.30,0,1)[:,None,None]*0.30; rgb=rgb*(1+band)+np.array([0.10,0.09,0.10])*band*k
    rgb*= (0.80+0.20*np.clip(v/0.25,0,1))[:,None,None]
    al=a[...,3]; cw=w//HP['cells']; uc=np.abs(((np.arange(w)%cw)+0.5)/cw-0.5)*2; vt=1-v      # vt : 0 racine -> 1 pointe (la racine est en haut de l'image)
    coeur=(uc[None,:]<0.90)&((np.arange(w)//cw)[None,:]<2)&(vt[:,None]<0.985); al=np.maximum(al,coeur.astype(np.float32))
    a[...,:3]=np.clip(rgb,0,1); a[...,3]=al; im.pixels.foreach_set(a.ravel()); im.filepath_raw=W6+"\\livraison\\"+name+".png"; im.file_format='PNG'; im.save(); return r,round(float(al.mean()),3)
def materiau_cheveux(name='chr_fantassin_v6_cheveux'):
    im=bpy.data.images.get(name) or bpy.data.images.load(W6+"\\livraison\\"+name+".png"); mat=bpy.data.materials.get('Cheveux6') or bpy.data.materials.new('Cheveux6'); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0]); t=nt.nodes.new('ShaderNodeTexImage'); t.image=im
    nt.links.new(t.outputs['Color'],b.inputs['Base Color']); nt.links.new(t.outputs['Alpha'],b.inputs['Alpha']); b.inputs['Roughness'].default_value=0.70; b.inputs['Specular IOR Level'].default_value=0.10
    mat.blend_method='CLIP'; mat.alpha_threshold=0.35; mat.use_backface_culling=False
    try: mat.surface_render_method='DITHERED'
    except Exception: pass
    return mat
def cheveux6(faire_atlas=False):
    G=meches(); nat=courbes_natives(G); o,tr=cartes(G)
    if faire_atlas or not os.path.exists(W6+r"\livraison\chr_fantassin_v6_cheveux.png"): at=atlas()
    else: at=None
    o.data.materials.clear(); o.data.materials.append(materiau_cheveux()); bpy.data.objects['HAIR6'].hide_render=True; bpy.data.objects['HAIR6'].hide_viewport=True
    import collections; return dict(meches=len(G),zones=dict(collections.Counter(g['kind'] for g in G)),natif=nat,tris=tr,atlas=at)
