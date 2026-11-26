# ================================================================= v4 : cheveux — courbes natives (guides + interpolation + frisure) puis cartes texturees
HAIR4=dict(seed=11,n_top=34,n_side=30,n_back=24,n_fringe=16,K=5)
def _scalp():
    cap=obj('CHEVEUX_COQUE'); co=np.array([v.co[:] for v in cap.data.vertices]); c=(co.min(0)+co.max(0))/2
    return cap,Vector(c),co
def hair_guides(seed=None):
    """Guides de coiffure poses par script sur le crane : epi a l'arriere du sommet, grandes meches en bataille vers l'avant et les cotes,
    frange qui tombe sur le front cote sain, cote consume degage, pointes relevees. Renvoie une liste de dict(pts, n, w, kind)."""
    import random
    H=HAIR4; random.seed(seed or H['seed']); cap,hc,co=_scalp(); bv=bvh_of([cap]+([obj('SKIN')] if 'SKIN' in bpy.data.objects else []))
    top=float(co[:,2].max()); crown=Vector((0.012,hc.y+0.050,top)); g=Vector((0,0,-1)); K=H['K']
    cand=[(p_.center.copy(),p_.normal.copy()) for p_ in cap.data.polygons if p_.normal.dot(p_.center-hc)>0 and p_.area>1e-5]
    def pick(test,n,seed_i=0):
        C=[c for c in cand if test(c[0])]
        if not C: return []
        P=np.array([c[0][:] for c in C]); d=np.full(len(C),1e9); sel=[seed_i%len(C)]
        for _ in range(min(n,len(C))-1):
            d=np.minimum(d,np.linalg.norm(P-P[sel[-1]],axis=1)); sel.append(int(d.argmax()))
        return [C[i] for i in sel]
    zf=lambda p:(p.z-hc.z)/(top-hc.z)          # 0 au milieu du crane, 1 au sommet
    out=[]
    def lock(p,n,kind):
        rad=p-crown; rad=rad-n*rad.dot(n); rad=rad.normalized() if rad.length>0.012 else Vector((random.uniform(-1,1),-1,0)).normalized()
        d=(Matrix.Rotation(math.radians(22+random.uniform(-28,28)),3,n)@rad).normalized()
        if kind=='top':   L=random.uniform(0.085,0.125); lift=random.uniform(0.75,1.25); grav=0.22; flick=random.uniform(0.2,0.7); w=random.uniform(0.050,0.068)
        elif kind=='fringe':
            L=random.uniform(0.045,0.068)*(0.75 if p.x>0.015 else 1.0); lift=random.uniform(0.45,0.7); grav=0.55; flick=random.uniform(0.2,0.6); w=random.uniform(0.038,0.052)
            d=Vector((random.uniform(-0.45,0.25)+(0.55 if p.x>0.02 else -0.10),-1,-0.25)); d=(d-n*d.dot(n)).normalized()
        elif kind=='side': L=random.uniform(0.060,0.090); lift=random.uniform(0.45,0.8); grav=0.70; flick=random.uniform(0.6,1.3); w=random.uniform(0.042,0.058)
        else:             L=random.uniform(0.055,0.085); lift=random.uniform(0.30,0.55); grav=0.85; flick=random.uniform(0.3,0.9); w=random.uniform(0.044,0.058)
        if kind=='top' and p.x>0.0: d=(d+Vector((0.35,0.15,0.25))).normalized()      # grand mouvement vers le haut cote consume
        pts=[p-n*0.004]; cur=p.copy(); dd=(d+n*lift).normalized(); step=L/K; nn=n.copy()
        for i in range(1,K+1):
            u=i/K; cur=cur+dd*step
            hit=bv.find_nearest(cur)
            if hit[0] is not None:
                hn=hit[1] if hit[1].dot(hit[0]-hc)>0 else -hit[1]; sd=(cur-hit[0]).dot(hn); need=0.007+0.012*u
                if sd<need: cur=cur+hn*(need-sd)
                nn=hn
            out_=(cur-hc); out_.z*=0.3; out_=out_.normalized() if out_.length>1e-4 else nn
            jit=Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))*0.16
            fl=flick*max(0.0,u-0.55)*2.2
            dd=(dd*1.0+g*grav*0.42*(1-0.6*max(0,u-0.6))+out_*fl*0.55+Vector((0,0,1))*fl*0.35+jit).normalized()
            pts.append(cur.copy())
        out.append(dict(pts=pts,n=n.copy(),w=w,kind=kind))
    for p,n in pick(lambda p: zf(p)>0.62 and not (p.y<hc.y-0.062 and zf(p)<0.86),H['n_top'],3): lock(p,n,'top')
    for p,n in pick(lambda p: p.y<hc.y-0.058 and 0.50<zf(p)<0.90,H['n_fringe'],5): lock(p,n,'fringe')
    for p,n in pick(lambda p: abs(p.x)>0.045 and zf(p)<=0.66 and p.y<hc.y+0.045,H['n_side'],7): lock(p,n,'side')
    for p,n in pick(lambda p: p.y>=hc.y+0.030 and zf(p)<=0.70,H['n_back'],9): lock(p,n,'back')
    return out
def hair_curves(G,name='HAIR_GUIDES'):
    """Ecrit les guides dans un objet Courbes de cheveux natif (attache a la surface du crane)."""
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    hc_=bpy.data.hair_curves.new(name); K=len(G[0]['pts']); hc_.add_curves([K]*len(G))
    pos=np.array([p[:] for g in G for p in g['pts']],dtype=np.float32); hc_.attributes['position'].data.foreach_set('vector',pos.ravel())
    rad=np.array([g['w']*0.02*(1-0.85*(i/(K-1))) for g in G for i in range(K)],dtype=np.float32)
    (hc_.attributes.get('radius') or hc_.attributes.new('radius','FLOAT','POINT')).data.foreach_set('value',rad)
    o=bpy.data.objects.new(name,hc_); bpy.context.scene.collection.objects.link(o)
    hc_.surface=obj('CHEVEUX_COQUE'); hc_.surface_uv_map='UVMap'
    return o
def hair_groom(density=9000.0):
    """Toison complete en courbes natives : interpolation entre guides, touffes, frisure, bruit (noeuds 'Hair' fournis avec Blender). Source de la texture a brins."""
    src=obj('HAIR_GUIDES'); name='HAIR_FULL'
    if name in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects[name])
    o=src.copy(); o.data=src.data.copy(); o.name=name; bpy.context.scene.collection.objects.link(o)
    ng=bpy.data.node_groups.get('fv4_hair') or bpy.data.node_groups.new('fv4_hair','GeometryNodeTree')
    ng.nodes.clear(); ng.interface.clear()
    ng.interface.new_socket('Geometry',in_out='INPUT',socket_type='NodeSocketGeometry'); ng.interface.new_socket('Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
    gi=ng.nodes.new('NodeGroupInput'); go=ng.nodes.new('NodeGroupOutput'); prev=gi.outputs[0]
    def add(gname,vals):
        nonlocal prev
        n=ng.nodes.new('GeometryNodeGroup'); n.node_tree=bpy.data.node_groups[gname]
        ng.links.new(prev,n.inputs[0])
        for k,v in vals.items():
            for s in n.inputs:
                if s.name==k and s.type not in('GEOMETRY',) and not (k=='Surface' and s.type!='OBJECT'):
                    try: s.default_value=v
                    except Exception as e: print('gn?',gname,k,e)
                    break
        prev=n.outputs[0]; return n
    it=add('Interpolate Hair Curves',{'Surface':obj('CHEVEUX_COQUE'),'Interpolation Guides':4,'Density':density,'Viewport Amount':1.0,'Follow Surface Normal':False,'Poisson Disk Distribution':True})
    uv=ng.nodes.new('GeometryNodeInputNamedAttribute'); uv.data_type='FLOAT_VECTOR'; uv.inputs[0].default_value='UVMap'
    for s in it.inputs:
        if s.name=='Surface UV Map': ng.links.new(uv.outputs[0],s)
    add('Clump Hair Curves',{'Factor':0.75,'Shape':0.35,'Tip Spread':0.004})
    add('Frizz Hair Curves',{'Factor':0.6,'Distance':0.004,'Shape':0.5})
    add('Hair Curves Noise',{'Factor':0.5,'Distance':0.006,'Scale':6.0})
    add('Set Hair Curve Profile',{'Replace Radius':True,'Radius':0.00035,'Shape':0.4})
    ng.links.new(prev,go.inputs[0])
    m=o.modifiers.new('fv4_hair','NODES'); m.node_group=ng
    dg=bpy.context.evaluated_depsgraph_get(); ev=o.evaluated_get(dg)
    try: n=len(ev.data.curves)
    except Exception: n=-1
    return n

def _gn_chain(name,surface,steps):
    ng=bpy.data.node_groups.get(name) or bpy.data.node_groups.new(name,'GeometryNodeTree'); ng.nodes.clear(); ng.interface.clear()
    ng.interface.new_socket('Geometry',in_out='INPUT',socket_type='NodeSocketGeometry'); ng.interface.new_socket('Geometry',in_out='OUTPUT',socket_type='NodeSocketGeometry')
    gi=ng.nodes.new('NodeGroupInput'); go=ng.nodes.new('NodeGroupOutput'); prev=gi.outputs[0]
    for gname,vals in steps:
        n=ng.nodes.new('GeometryNodeGroup'); n.node_tree=bpy.data.node_groups[gname]; ng.links.new(prev,n.inputs[0])
        for k,v in vals.items():
            for s in n.inputs:
                if s.name==k and s.type!='GEOMETRY':
                    try: s.default_value=v
                    except Exception as e: print('gn?',gname,k,e)
                    break
        if gname=='Interpolate Hair Curves':
            uv=ng.nodes.new('GeometryNodeInputNamedAttribute'); uv.data_type='FLOAT_VECTOR'; uv.inputs[0].default_value='UVMap'
            for s in n.inputs:
                if s.name=='Surface UV Map': ng.links.new(uv.outputs[0],s)
                if s.name=='Surface' and s.type=='OBJECT': s.default_value=surface
        prev=n.outputs[0]
    ng.links.new(prev,go.inputs[0]); return ng
def hair_atlas(name='chr_fantassin_v4_cheveux',res=(2048,1024),cells=4,seed=5):
    """Texture a brins : quatre touffes en courbes de cheveux natives (guides, interpolation, touffes, frisure, bruit), rendues a plat en RGBA."""
    import random; random.seed(seed)
    sc0=bpy.context.window.scene; sc=bpy.data.scenes.get('HAIR_ATLAS')
    if sc: bpy.data.scenes.remove(sc)
    sc=bpy.data.scenes.new('HAIR_ATLAS'); bpy.context.window.scene=sc
    mat=bpy.data.materials.get('fv4_hair_atlas') or bpy.data.materials.new('fv4_hair_atlas'); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); em=nt.nodes.new('ShaderNodeEmission'); nt.links.new(em.outputs[0],out.inputs[0])
    hi=nt.nodes.new('ShaderNodeHairInfo'); ramp=nt.nodes.new('ShaderNodeValToRGB'); nt.links.new(hi.outputs['Intercept'],ramp.inputs[0])
    ramp.color_ramp.elements[0].color=(0.016,0.009,0.006,1); ramp.color_ramp.elements[1].color=(0.085,0.048,0.030,1); ramp.color_ramp.elements[1].position=0.85
    mul=nt.nodes.new('ShaderNodeMixRGB'); mul.blend_type='MULTIPLY'; mul.inputs[0].default_value=1.0; nt.links.new(ramp.outputs[0],mul.inputs[1])
    mr=nt.nodes.new('ShaderNodeMapRange'); mr.inputs[3].default_value=0.55; mr.inputs[4].default_value=1.55; nt.links.new(hi.outputs['Random'],mr.inputs[0]); nt.links.new(mr.outputs[0],mul.inputs[2]); nt.links.new(mul.outputs[0],em.inputs[0])
    for c in range(cells):
        x0=c-cells/2+0.5; me=bpy.data.meshes.new('ha_strip%d'%c); half=0.30 if c<2 else 0.22
        me.from_pydata([(x0-half,-0.02,0.93),(x0+half,-0.02,0.93),(x0+half,0.02,0.93),(x0-half,0.02,0.93)],[],[(0,1,2,3)]); me.uv_layers.new(name='UVMap')
        for l,uvc in zip(me.uv_layers[0].data,((0,0),(1,0),(1,1),(0,1))): l.uv=uvc
        st=bpy.data.objects.new('ha_strip%d'%c,me); sc.collection.objects.link(st); st.hide_render=True
        K=9; ng_=3 if c<2 else 2; hcv=bpy.data.hair_curves.new('ha_g%d'%c); hcv.add_curves([K]*ng_); pos=[]
        tipx=x0+random.uniform(-0.10,0.10)
        for k in range(ng_):
            rx=x0+(k/(ng_-1)-0.5)*2*half*0.8; tx=tipx+(k/(ng_-1)-0.5)*(0.10 if c%2==0 else 0.26); ph=random.uniform(0,6); amp=random.uniform(0.02,0.06)
            for i in range(K):
                u=i/(K-1); x=rx+(tx-rx)*u**1.3+amp*math.sin(u*4.2+ph)*u; pos+=[x,0.0,0.93-1.84*u*(1.0 if k==ng_//2 else random.uniform(0.86,0.99))]
        hcv.attributes['position'].data.foreach_set('vector',np.array(pos,dtype=np.float32))
        go_=bpy.data.objects.new('ha_g%d'%c,hcv); sc.collection.objects.link(go_); hcv.surface=st; hcv.surface_uv_map='UVMap'; hcv.materials.append(mat)
        ng=_gn_chain('fv4_hair_atlas%d'%c,st,[('Interpolate Hair Curves',{'Interpolation Guides':3,'Density':(42000.0 if c<2 else 26000.0),'Viewport Amount':1.0,'Follow Surface Normal':False,'Poisson Disk Distribution':False,'Distance to Guides':1.0,'Seed':seed+c}),
            ('Clump Hair Curves',{'Factor':0.85,'Shape':0.6,'Tip Spread':0.02,'Seed':seed+c}),('Frizz Hair Curves',{'Factor':0.7,'Distance':0.018,'Shape':0.6,'Seed':seed+c}),
            ('Hair Curves Noise',{'Factor':0.6,'Distance':0.035,'Scale':2.2,'Seed':seed+c}),('Trim Hair Curves',{'Scale Uniform':True,'Replace Length':False,'Length Factor':1.0,'Random Offset':0.30,'Seed':seed+c}),
            ('Set Hair Curve Profile',{'Replace Radius':True,'Radius':0.0062,'Shape':0.3})])
        m=go_.modifiers.new('gn','NODES'); m.node_group=ng
    cam=bpy.data.objects.new('ha_cam',bpy.data.cameras.new('ha_cam')); sc.collection.objects.link(cam); sc.camera=cam
    cam.data.type='ORTHO'; cam.data.ortho_scale=cells; cam.location=(0,-5,0); cam.rotation_euler=(math.radians(90),0,0)
    sc.render.engine='BLENDER_EEVEE_NEXT'; sc.render.resolution_x,sc.render.resolution_y=res; sc.render.film_transparent=True; sc.render.image_settings.file_format='PNG'; sc.render.image_settings.color_mode='RGBA'
    sc.view_settings.view_transform='Standard'; sc.eevee.taa_render_samples=32
    w=bpy.data.worlds.new('ha_w'); sc.world=w; w.use_nodes=True; [n_ for n_ in w.node_tree.nodes if n_.type=='BACKGROUND'][0].inputs[0].default_value=(0,0,0,1)
    path=W+"\\livraison\\"+name+"_brut.png"; os.makedirs(W+r"\livraison",exist_ok=True); sc.render.filepath=path; bpy.ops.render.render(write_still=True,scene=sc.name)
    dg=bpy.context.evaluated_depsgraph_get(); n=0
    for o in sc.collection.objects:
        if o.type=='CURVES':
            try: n+=len(o.evaluated_get(dg).data.curves)
            except Exception: pass
    bpy.context.window.scene=sc0
    im=bpy.data.images.load(path,check_existing=False); a=np.zeros(res[0]*res[1]*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(res[1],res[0],4); bpy.data.images.remove(im)
    al=a[...,3:4]; rgb=a[...,:3].copy()
    # couleur etalee sous les brins (evite un lisere noir), alpha renforce, racine pleine
    cov=al[...,0]>0.5; fill=rgb.copy()
    for _ in range(12):
        acc=np.zeros_like(fill); cnt=np.zeros(cov.shape)
        for ax,sh in ((0,1),(0,-1),(1,1),(1,-1)):
            f=np.roll(cov,sh,ax); acc+=np.roll(fill,sh,ax)*f[...,None]; cnt+=f
        new=(~cov)&(cnt>0); fill[new]=acc[new]/cnt[new][:,None]; cov|=new
    fill[~cov]=np.array([0.10,0.06,0.04]); alpha=np.clip(al[...,0]*2.2,0,1)
    # pointes effilees et irregulieres : chaque colonne de brins s'arrete a une longueur propre, la touffe se resserre vers la pointe
    rs=np.random.RandomState(seed); Hh,Ww=alpha.shape; cw=Ww//cells; vv=1-(np.arange(Hh)+0.5)/Hh       # 0 racine (haut de l'image) -> 1 pointe
    for c in range(cells):
        n_=rs.rand(cw); 
        for _ in range(3): n_=(n_+np.roll(n_,1)+np.roll(n_,-1))/3
        n_=(n_-n_.min())/(n_.max()-n_.min()+1e-9); big=np.interp(np.arange(cw),np.linspace(0,cw,7),rs.rand(7))
        uc=np.abs((np.arange(cw)+0.5)/cw-0.5)*2; tip=(0.55+0.45*(0.6*big+0.4*n_))*(1-0.55*uc**1.6)
        keep=(vv[:,None]<tip[None,:]); soft=np.clip((tip[None,:]-vv[:,None])/0.10,0,1)
        alpha[:,c*cw:(c+1)*cw]*=keep*soft**0.5
    fill=fill*0.62
    outp=np.dstack([fill,alpha]); im=bpy.data.images.get(name)
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new(name,res[0],res[1],alpha=True); im.pixels.foreach_set(outp.ravel().astype(np.float32)); im.filepath_raw=W+"\\livraison\\"+name+".png"; im.file_format='PNG'; im.save()
    return n,float(alpha.mean())
def hair_material4():
    im=bpy.data.images.get('chr_fantassin_v4_cheveux') or bpy.data.images.load(W+"\\livraison\\chr_fantassin_v4_cheveux.png")
    mat=bpy.data.materials.get('Fantassin_cheveux') or bpy.data.materials.new('Fantassin_cheveux'); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0])
    t=nt.nodes.new('ShaderNodeTexImage'); t.image=im; nt.links.new(t.outputs['Color'],b.inputs['Base Color']); nt.links.new(t.outputs['Alpha'],b.inputs['Alpha'])
    b.inputs['Roughness'].default_value=0.72; b.inputs['Specular IOR Level'].default_value=0.15
    mat.blend_method='CLIP'; mat.alpha_threshold=0.38; mat.use_backface_culling=False
    try: mat.surface_render_method='DITHERED'
    except Exception: pass
    return mat
def hair_cards4(G,cells=4,children=12,seed=3):
    """Cartes : un ruban courbe par guide (creux, pointe effilee), plus des meches filles interpolees entre guides voisins (couche du dessus)."""
    import random; random.seed(seed); cap,hc,co=_scalp(); bm=bmesh.new(); uvl=bm.loops.layers.uv.new('UVMap')
    P0=np.array([g['pts'][0][:] for g in G]); locks=list(G)
    for _ in range(children):
        i=random.randrange(len(G)); a=G[i]
        if a['kind'] not in('top','side','fringe'): continue
        d=np.linalg.norm(P0-P0[i],axis=1); d[i]=9; j=int(d.argmin()); b=G[j]; t=random.uniform(0.3,0.7); lift=random.uniform(0.006,0.016)
        pts=[pa.lerp(pb,t)+((pa.lerp(pb,t)-hc).normalized()*lift*(k/(len(a['pts'])-1))**0.7)+Vector((random.uniform(-1,1),random.uniform(-1,1),random.uniform(-1,1)))*0.004*k for k,(pa,pb) in enumerate(zip(a['pts'],b['pts']))]
        locks.append(dict(pts=pts,n=a['n'],w=min(a['w'],b['w'])*0.72,kind='child'))
    for g in locks:
        pts=g['pts']; S=len(pts)-1; col=(random.choice((0,1)) if g['kind'] in('top','back','side') else random.choice((0,1,2))) if g['kind']!='child' else random.choice((2,3)); rows=[]
        flip=random.random()<0.5
        for i in range(S+1):
            u=i/S; t=(pts[min(i+1,S)]-pts[max(i-1,0)]).normalized(); o_=(pts[i]-hc); o_=(o_-t*o_.dot(t)); o_=o_.normalized() if o_.length>1e-4 else g['n']
            sd=t.cross(o_).normalized(); ww=g['w']*0.5*(0.70+0.30*math.sin(min(1.0,u/0.4)*math.pi/2))*(1-0.55*max(0.0,u-0.55)/0.45); cup=ww*0.30
            rows.append([bm.verts.new(pts[i]-sd*ww),bm.verts.new(pts[i]+o_*cup),bm.verts.new(pts[i]+sd*ww)])
        for i in range(S):
            for j in range(2):
                f=bm.faces.new((rows[i][j],rows[i][j+1],rows[i+1][j+1],rows[i+1][j]))
                for l,(jj,ii) in zip(f.loops,((j,i),(j+1,i),(j+1,i+1),(j,i+1))):
                    uu=jj/2.0; uu=1-uu if flip else uu
                    l[uvl].uv=((col+0.03+0.94*uu)/cells,1.0-(0.012+0.976*ii/S))
    bm.normal_update(); o=new_obj('HAIRCARDS'); bm.to_mesh(o.data); bm.free()
    for p_ in o.data.polygons: p_.use_smooth=True
    return o,len(locks)
def attach_hair4():
    src=obj('HAIRCARDS')
    if 'Cheveux' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['Cheveux'])
    o=src.copy(); o.data=src.data.copy(); o.name='Cheveux'; o.data.name='Cheveux'; bpy.context.scene.collection.objects.link(o); o.hide_viewport=False; o.hide_render=False
    set_weights(o,{'mixamorig:Head':1.0}); o.data.materials.clear(); o.data.materials.append(hair_material4())
    o.parent=rig(); o.matrix_parent_inverse=rig().matrix_world.inverted(); m=o.modifiers.new('Armature','ARMATURE'); m.object=rig(); src.hide_viewport=True; src.hide_render=True; return o
def cheveux4(atlas=False):
    G=hair_guides(); hair_curves(G); o,n=hair_cards4(G); 
    if atlas or 'chr_fantassin_v4_cheveux' not in bpy.data.images: hair_atlas()
    attach_hair4(); return n,sum(len(p_.vertices)-2 for p_ in o.data.polygons)
