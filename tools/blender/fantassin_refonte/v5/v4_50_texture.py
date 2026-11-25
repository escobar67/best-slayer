# ================================================================= v4 : cuissons (normale, occlusion, courbure), tables CC0, textures finales
MICRO_SRC=dict(cuir=('brown_leather_disp_1k.png','brown_leather_rough_1k.png'),tissu=('rough_linen_disp_1k.png','rough_linen_rough_1k.png'),
               pierre=('dark_rock_disp_1k.png','dark_rock_rough_1k.png'),metal=('Metal012_1K-JPG_Displacement.jpg','Metal012_1K-JPG_Roughness.jpg'),cuir2=('Leather026_1K-JPG_Displacement.jpg','Leather026_1K-JPG_Roughness.jpg'))
MICRO_MAP=[('cuir',('tunique','jupe','cuir_brun','botte'),3.0,0.0011),('cuir2',('cuir_noir','semelle'),4.0,0.0009),('tissu',('pantalon','bandage'),5.0,0.0007),
           ('pierre',('pierre','cape'),2.2,0.0022),('metal',('laiton',),6.0,0.0003)]
DARK=dict(tunique=(0.74,0.72,0.72),pantalon=(0.72,0.72,0.74),jupe=(0.80,0.78,0.78),botte=(0.85,0.84,0.84))
def load_gray(fn,size=256):
    im=bpy.data.images.load(W+"\\textures_cc0\\"+fn,check_existing=False); w,h=im.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); bpy.data.images.remove(im)
    a=a.reshape(h,w,4)[...,0].astype(np.float64); k=w//size; return a[:size*k,:size*k].reshape(size,k,size,k).mean((1,3))
def micro_tables():
    return {k:dict(disp=load_gray(d),rough=load_gray(r)) for k,(d,r) in MICRO_SRC.items()}
def pose_T_none(): pass
def bakes4():
    show_only(names={'Fantassin'})
    bake('POS0','bk_pos'); bake('MID','bk_mid'); bake('AO','bk_ao'); bake('NOBJ','bk_nobj')
    bake('POS','bk_post',pose_fn=pose_planche); bake('NOBJ','bk_nort',pose_fn=pose_planche)
    bake('NTAN','bk_ntan',hi='CORPS_HI'); show_only(names={'Fantassin'}); reset_pose(); zbuffers()
def hipoly_bake4():
    """Haut-poly : bas-poly subdivise (x16) puis deplace par la carte de hauteur (plaques, rivets, fissures, grain) ; cuisson Cycles normale + occlusion + courbure (Pointiness)."""
    f=obj('Fantassin'); H=np.load(W+r"\bakes\hgt.npy")
    im=bpy.data.images.get('hgt_disp')
    if im: bpy.data.images.remove(im)
    im=bpy.data.images.new('hgt_disp',H.shape[1],H.shape[0],alpha=False,float_buffer=True); im.colorspace_settings.name='Non-Color'
    a=np.ones(H.shape+(4,),dtype=np.float32); a[...,0]=a[...,1]=a[...,2]=H*100.0+0.5; im.pixels.foreach_set(a.ravel())
    tex=bpy.data.textures.get('hgt_tex') or bpy.data.textures.new('hgt_tex','IMAGE'); tex.image=im; tex.extension='EXTEND'
    if 'Fantassin_HI' in bpy.data.objects: bpy.data.objects.remove(bpy.data.objects['Fantassin_HI'])
    hi=f.copy(); hi.data=f.data.copy(); hi.name='Fantassin_HI'; bpy.context.scene.collection.objects.link(hi)
    for m in list(hi.modifiers): hi.modifiers.remove(m)
    hi.parent=None; hi.matrix_world.identity(); reset_pose(); act(hi)
    m=hi.modifiers.new('sub','SUBSURF'); m.subdivision_type='SIMPLE'; m.levels=2; m.render_levels=2
    d=hi.modifiers.new('disp','DISPLACE'); d.texture=tex; d.texture_coords='UV'; d.direction='NORMAL'; d.mid_level=0.5; d.strength=0.01
    bpy.ops.object.modifier_apply(modifier='sub'); bpy.ops.object.modifier_apply(modifier='disp')
    n=len(hi.data.polygons)
    bake('NTAN','bk_ntan_hi',hi='Fantassin_HI'); bake('AOHI','bk_ao_hi',hi='Fantassin_HI')
    # courbure : le haut-poly emet sa 'Pointiness', cuite vers le bas-poly
    cm=bpy.data.materials.get('fv4_curv') or bpy.data.materials.new('fv4_curv'); cm.use_nodes=True; nt=cm.node_tree; nt.nodes.clear()
    o_=nt.nodes.new('ShaderNodeOutputMaterial'); e_=nt.nodes.new('ShaderNodeEmission'); g_=nt.nodes.new('ShaderNodeNewGeometry'); nt.links.new(g_.outputs['Pointiness'],e_.inputs[0]); nt.links.new(e_.outputs[0],o_.inputs[0])
    hi.data.materials.clear(); hi.data.materials.append(cm)
    for p_ in hi.data.polygons: p_.material_index=0
    im2=bake_img('bk_curv'); mat_nodes('plain',im2); act(f); hi.hide_viewport=False; hi.hide_render=False; hi.hide_set(False); hi.select_set(True)
    bpy.ops.object.bake(type='EMIT',margin=0,use_clear=True,use_selected_to_active=True,cage_extrusion=0.012,max_ray_distance=0.03)
    a=np.zeros(RES*RES*4,dtype=np.float32); im2.pixels.foreach_get(a); np.save(W+"\\bakes\\bk_curv.npy",a.reshape(RES,RES,4))
    bpy.data.objects.remove(hi); show_only(names={'Fantassin'}); return n
def texture4(name='Fantassin',prefix='chr_fantassin_v5',opt=None):
    import importlib, peinture4base as peinture; importlib.reload(peinture)
    o=dict(micro=micro_tables(),micro_map=MICRO_MAP,dark=DARK); o.update(opt or {})
    R_=peinture.paint3(paint_params(),o); cov=R_['cov']; mid=R_['mid']
    nhi=hipoly_bake4()
    nh=np.load(W+r"\bakes\bk_ntan_hi.npy")[...,:3].astype(np.float64)*2-1; nb=np.load(W+r"\bakes\bk_ntan.npy")[...,:3].astype(np.float64)*2-1
    aoh=np.clip(np.load(W+r"\bakes\bk_ao_hi.npy")[...,0],0,1); cu=np.load(W+r"\bakes\bk_curv.npy")[...,0].astype(np.float64)
    nd=R_['normal'][...,:3]*2-1                      # detail fin (pores, grain CC0, griffures) tire de la hauteur en pleine resolution
    okh=np.abs(np.linalg.norm(nh,axis=2)-1)<0.25; skin=(mid==MATS.index('peau')+1)&(np.abs(np.linalg.norm(nb,axis=2)-1)<0.2)
    n=np.where(okh[...,None],nh,np.array([0,0,1.0])[None,None,:]).copy(); z_=np.maximum(n[...,2],0.2); zd=np.maximum(nd[...,2],0.2)
    sx=n[...,0]/z_+nd[...,0]/zd; sy=n[...,1]/z_+nd[...,1]/zd
    zb=np.maximum(nb[...,2],0.2); sx=np.where(skin,sx+nb[...,0]/zb,sx); sy=np.where(skin,sy+nb[...,1]/zb,sy)
    n=np.dstack([sx,sy,np.ones_like(sx)]); n/=np.linalg.norm(n,axis=2,keepdims=True); R_['normal']=peinture.pad_img(n*0.5+0.5,cov)
    # courbure -> usure d'aretes (convexe : eclairci, lisse) et crasse de creux (concave : assombri, mat)
    ok=cov&(cu>0.01); c0=np.median(cu[ok]) if ok.any() else 0.5; cv=np.where(ok,cu-c0,0.0); s_=np.std(cv[ok]) if ok.any() else 0.05
    wear=np.clip(cv/(3.0*s_)-0.25,0,1); cav=np.clip(-cv/(3.0*s_)-0.25,0,1)
    hard=np.isin(mid,[MATS.index(m)+1 for m in ('tunique','jupe','cuir_brun','cuir_noir','botte','semelle','pierre','cape','laiton')])
    A=R_['albedo'].copy(); wk=(wear*hard*0.55)[...,None]; A=A*(1-wk)+np.clip(A*1.9+0.05,0,1)*wk; A=A*(1-0.45*(cav*hard))[...,None]
    R_['albedo']=peinture.pad_img(np.where(cov[...,None],np.clip(A,0,1),0),cov)
    orm=R_['orm'].copy(); orm[...,0]=np.where(cov,np.clip(orm[...,0]*(0.45+0.55*aoh)*(1-0.3*cav),0,1),orm[...,0]); orm[...,1]=np.where(cov&hard,np.clip(orm[...,1]-0.22*wear+0.12*cav,0.05,1),orm[...,1]); R_['orm']=peinture.pad_img(orm,cov)
    R_['stats'].update(haut_poly_faces=nhi,courbure_usure=float((wear*hard)[cov].mean()),micro=R_['micro'])
    # coutures : les texels du bord d'ilot sont repris depuis l'interieur (plus de trait le long des coutures, nez et levres compris)
    # faces de raccord etirees dans le plan median (fermeture de la bouche, nez) : leurs texels bordent l'ilot du demi-visage et y deposent un trait sombre
    P_=np.load(W+r"\bakes\bk_pos.npy")[...,:3].astype(np.float64); X_=P_[...,0]; gx=np.abs(np.roll(X_,-1,1)-np.roll(X_,1,1))+np.abs(np.roll(X_,-1,0)-np.roll(X_,1,0))
    junk=cov&(gx<1.2e-4)&(np.abs(X_)<0.001)&np.roll(cov,1,1)&np.roll(cov,-1,1)&np.roll(cov,1,0)&np.roll(cov,-1,0)
    for _ in range(2): junk=junk|(cov&(np.abs(X_)<0.001)&(np.roll(junk,1,1)|np.roll(junk,-1,1)|np.roll(junk,1,0)|np.roll(junk,-1,0))&(gx<4e-4)); R_['stats']['texels_etires']=int(junk.sum())
    ce=peinture.erode(peinture.erode(cov&~junk))
    for k in ('albedo','normal','orm','emission'):
        R_[k]=peinture.pad_img(np.where(ce[...,None],R_[k][...,:3],0.0),ce,24)
    R_['normal'][~(ce|(R_['normal'].sum(2)>0))]=(0.5,0.5,1.0)
    T={k:save_png('%s_%s'%(prefix,k),R_[k],k=='albedo') for k in ('albedo','normal','orm','emission')}
    mat=final_material(T,name); f=obj(name)
    f.data.materials.clear(); f.data.materials.append(mat)
    for p_ in f.data.polygons: p_.material_index=0
    return R_

def _uv_attr(me,vals):
    """Rasterise une valeur par sommet dans l'espace UV (pour peindre par position)."""
    return None
def armes4():
    """Epee et lames : acier sombre, laiton net (garde et pommeau de l'epee, par position), turquoise conserve. Ni rouille ni jaune tache."""
    out={}
    for n in ('Epee','Lames'):
        o=obj(n); me=o.data; mat=me.materials[0]
        if not mat.name.endswith('_v4'):
            mat=mat.copy(); mat.name=n+'_v4'; me.materials[0]=mat
        nd=[x for x in mat.node_tree.nodes if x.type=='TEX_IMAGE' and x.image and any(l.to_socket.name=='Base Color' for l in x.outputs[0].links)][0]
        im=nd.image; w,h=im.size; a=np.zeros(w*h*4,dtype=np.float32); im.pixels.foreach_get(a); a=a.reshape(h,w,4)
        r,g,b=a[...,0],a[...,1],a[...,2]; lum=(r+g+b)/3; teal=(g>r*1.25)&(b>r*1.25)&(g>0.12)
        # detail : luminance adoucie (les taches jaunes disparaissent), recentree
        L=lum.copy()
        for _ in range(2): L=(L+np.roll(L,1,0)+np.roll(L,-1,0)+np.roll(L,1,1)+np.roll(L,-1,1))/5
        det=np.clip(0.80+1.2*(lum*0.35+L*0.65-np.median(L)),0.55,1.25)
        # masque laiton par position (epee seulement) : garde et pommeau
        brass=np.zeros((h,w),bool)
        if n=='Epee':
            uv=me.uv_layers[0].data; Z=np.full((h,w),9.0,dtype=np.float32)
            for p_ in me.polygons:
                li=list(p_.loop_indices); vi=list(p_.vertices)
                for k in range(1,len(li)-1):
                    tri=[(uv[li[0]].uv,me.vertices[vi[0]].co),(uv[li[k]].uv,me.vertices[vi[k]].co),(uv[li[k+1]].uv,me.vertices[vi[k+1]].co)]
                    P=[(t[0].x*w,t[0].y*h) for t in tri]; zz=[t[1].z for t in tri]; xx=[abs(t[1].x) for t in tri]
                    x0=int(max(0,math.floor(min(q[0] for q in P))-1)); x1=int(min(w-1,math.ceil(max(q[0] for q in P))+1)); y0=int(max(0,math.floor(min(q[1] for q in P))-1)); y1=int(min(h-1,math.ceil(max(q[1] for q in P))+1))
                    if x1<x0 or y1<y0: continue
                    d=(P[1][1]-P[2][1])*(P[0][0]-P[2][0])+(P[2][0]-P[1][0])*(P[0][1]-P[2][1])
                    if abs(d)<1e-9: continue
                    xs,ys=np.meshgrid(np.arange(x0,x1+1)+0.5,np.arange(y0,y1+1)+0.5)
                    l1=((P[1][1]-P[2][1])*(xs-P[2][0])+(P[2][0]-P[1][0])*(ys-P[2][1]))/d; l2=((P[2][1]-P[0][1])*(xs-P[2][0])+(P[0][0]-P[2][0])*(ys-P[2][1]))/d; l3=1-l1-l2
                    ins=(l1>=-0.15)&(l2>=-0.15)&(l3>=-0.15); zv=l1*zz[0]+l2*zz[1]+l3*zz[2]
                    Z[y0:y1+1,x0:x1+1]=np.where(ins,zv,Z[y0:y1+1,x0:x1+1])
            co=np.array([v.co[:] for v in me.vertices]); zmin=co[:,2].min()
            # garde : tranche la plus large pres de la poignee
            zs=np.linspace(-0.1,0.2,61); wid=[np.abs(co[np.abs(co[:,2]-z_)<0.01,0]).max() if (np.abs(co[:,2]-z_)<0.01).any() else 0 for z_ in zs]; zg=float(zs[int(np.argmax(wid))])
            brass=((np.abs(Z-zg)<0.035)|((Z<zmin+0.055)&(Z<9)))&(Z<9); out['garde_z']=round(zg,3)
        o3=a.copy(); steel=np.array([0.115,0.125,0.145]); br=np.array([0.44,0.33,0.15])
        o3[...,:3]=steel[None,None,:]*det[...,None]
        if n=='Epee':      # v5 (splash art) : lame-dalle turquoise craquelee, base gris pierre
            zb0=out['garde_z']+0.05; zmax=float(co[:,2].max()); tt=np.clip((Z-zb0)/(zmax-zb0),0,1); rs=np.random.RandomState(3); nz=rs.rand(h//16+1,w//16+1); nz=np.kron(nz,np.ones((16,16)))[:h,:w]
            blade=(Z<9)&(Z>zb0); kk=np.clip((tt-0.22+0.10*(nz-0.5))/0.06,0,1)
            pierre=np.array([0.34,0.335,0.33])[None,None,:]*det[...,None]; turq=np.array([0.035,0.19,0.23])[None,None,:]*(0.7+0.6*det[...,None])
            mixc=pierre*(1-kk[...,None])+turq*kk[...,None]; o3[blade,:3]=mixc[blade]
        o3[brass,:3]=br[None,:]*np.clip(0.9+0.5*(L[brass]-np.median(L)),0.88,1.08)[:,None]      # laiton net : plus de mouchetis
        o3[teal,:3]=a[teal,:3]
        im2=bpy.data.images.get(n.lower()+'_albedo_v4')
        if im2: bpy.data.images.remove(im2)
        im2=bpy.data.images.new(n.lower()+'_albedo_v4',w,h,alpha=False); im2.pixels.foreach_set(np.clip(o3,0,1).ravel()); im2.pack(); nd.image=im2
        for x in mat.node_tree.nodes:
            if x.type=='BSDF_PRINCIPLED':
                for sk_,v_ in (('Metallic',0.45 if n=='Epee' else 0.9),('Roughness',0.62 if n=='Epee' else 0.38)):
                    if not x.inputs[sk_].is_linked: x.inputs[sk_].default_value=v_
        out[n]=dict(laiton=float(brass.mean()),turquoise=float(teal.mean()))
    return out
def tout(tex=True,atlas=False):
    """Chaine complete v4."""
    r=construire(); placer_lames(0.0,0.03,1.0); h=cheveux4(atlas=atlas); f=obj('Fantassin'); u=pack_uv(f); bake_setup(); bakes4()
    R_=texture4() if tex else None; w=armes4(); return dict(depen=r,cheveux=h,uv=round(u,3),stats=R_['stats'] if R_ else None,armes=w)

def gros_plans(prefix='g',eng='BLENDER_EEVEE_NEXT'):
    studio(); show_only(names=VISIBLE); reset_pose(); fs=[]
    hd=hp('Head'); c=Vector((0,-0.05,hd.z+0.085))
    for k,eye,tg,lens,res in (('portrait',(0.28,-1.25,c.z+0.02),c,105,(900,1000)),('visage',(0.0,-0.75,c.z),c+Vector((0,0,-0.005)),120,(900,1000)),('machoire',(0.45,-0.55,c.z-0.10),c+Vector((0.02,0,-0.06)),120,(900,1000)),
                             ('epauliere',(0.75,-1.2,1.62),(0.2,0,1.42),80,(900,1000)),('epauliere_dos',(0.7,1.2,1.62),(0.2,0,1.40),80,(900,1000)),('main',(-0.75,-0.75,0.95),(-0.40,-0.08,0.86),100,(900,1000))):
        shot(prefix+'_'+k,eye,tg,lens=lens,res=res,engine=eng); fs.append(W+"\\renders\\"+prefix+'_'+k+".png")
    return fs

def controles():
    """Controles chiffres du maillage livre (corps + cheveux)."""
    out={}
    for n in ('Fantassin','Cheveux','Epee','Lames'):
        o=obj(n); me=o.data; bm=bmesh.new(); bm.from_mesh(me); bm.normal_update()
        r=dict(tris=sum(len(f.verts)-2 for f in bm.faces),sommets=len(bm.verts),non_manifold=sum(1 for e in bm.edges if len(e.link_faces)>2),bords=sum(1 for e in bm.edges if e.is_boundary),
               degenerees=sum(1 for f in bm.faces if f.calc_area()<1e-10),isoles=sum(1 for v in bm.verts if not v.link_faces),doubles=len(bmesh.ops.find_doubles(bm,verts=bm.verts,dist=1e-6)['targetmap']))
        # normales : aretes dont les deux faces tournent en sens contraire
        r['aretes_sens_incoherent']=sum(1 for e in bm.edges if len(e.link_faces)==2 and not e.is_contiguous)
        bm.free()
        if o.vertex_groups:
            cnt=[len([g for g in v.groups if g.weight>1e-5]) for v in me.vertices]; sm=[sum(g.weight for g in v.groups) for v in me.vertices]
            r.update(influences_max=max(cnt),sans_poids=sum(1 for c in cnt if c==0),somme_min=round(min(sm),4),somme_max=round(max(sm),4))
        out[n]=r
    return out
def normales_inversees(n_dir=14):
    """Faces du corps vues de dos depuis l'exterieur : pour chaque face, rayon depuis son centre le long de sa normale ; si la face est a l'air libre des deux cotes on ne conclut pas, on compte celles dont la normale pointe vers l'interieur du volume ferme du corps."""
    if not PROXY: proxy_build()
    bv,_=proxy_bvh(); f=obj('Fantassin'); me=f.data; bad=0; tot=0
    pc=np.zeros(len(me.polygons),dtype=np.int32); me.attributes['piece'].data.foreach_get('value',pc)
    for p_,c in zip(me.polygons,pc):
        if MATS[c%100] in('peau','tunique','pantalon'):
            pt,nr,fi,d=bv.find_nearest(p_.center)
            if pt is None or d>0.02: continue
            tot+=1
            if nr.dot(p_.normal)<-0.2: bad+=1
    return bad,tot
