
# ================= v6 : peinture de la tete (albedo, normale, ORM, emission) a partir des cuissons du sculpt
import bpy,os,json,math,time
import numpy as np
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6"
_N={}; exec(compile(open(W6+r"\scripts\peinture4base.py",encoding='utf-8').read(),'peinture4base','exec'),_N)
sst=_N['sst']; vnoise=_N['vnoise']; fbm=_N['fbm']; hash3=_N['hash3']; seg_dist2=_N['seg_dist2']; pad_img=_N['pad_img']; normal_from_height=_N['normal_from_height']
POS_C=np.array((0.0,-0.04,1.61)); POS_S=2.5; TEAL=np.array([64,242,217])/255.0
OE=dict(xi=0.0195,xo=0.0458,zi=1.6755,zo=1.6808,up=0.0035,lo=0.0023,pk=0.50,R=0.0130,cy=-0.1172,ex=0.0316,ez=1.6782)
EYE_UV=dict(L=(0.070,0.065),R=(0.200,0.065),r=0.055)
PP=dict(peau=(0.60,0.425,0.345),ombre=(0.25,0.135,0.125),levres=(0.60,0.35,0.32),sourcil=(0.115,0.07,0.06),
        sourcil_pts=[(0.0060,1.6880),(0.016,1.6930),(0.030,1.6985),(0.042,1.6995),(0.052,1.6975),(0.060,1.6935)],sourcil_ep=[0.0036,0.0040,0.0036,0.0029,0.0018,0.0006],
        xb_z=[1.44,1.47,1.52,1.56,1.60,1.63,1.645,1.68,1.70,1.74,1.79],xb_x=[-0.035,-0.018,0.004,0.030,0.024,0.018,0.014,0.008,0.003,0.0,0.0],
        cell=0.0068,veine=0.0021,eclair=0.00050,halo=0.0032,lip_dz=0.0)
def worley3c(p,f,seed=0):
    """Voronoi 3D : F1, F2 et position du germe le plus proche."""
    q=p*f; i=np.floor(q).astype(np.int64); F1=np.full(len(p),9.0); F2=np.full(len(p),9.0); C=np.zeros_like(q)
    for dx in (-1,0,1):
        for dy in (-1,0,1):
            for dz in (-1,0,1):
                c=i+np.array([dx,dy,dz]); o=np.c_[hash3(c[:,0],c[:,1],c[:,2],seed),hash3(c[:,0],c[:,1],c[:,2],seed+5),hash3(c[:,0],c[:,1],c[:,2],seed+9)]; g=c+o
                d=np.linalg.norm(q-g,axis=1); up=d<F1; F2=np.where(up,F1,np.minimum(F2,d)); C=np.where(up[:,None],g,C); F1=np.where(up,d,F1)
    return F1,F2,C/f
def dist_polys(p,lines):
    """Distance 3D aux polylignes ; renvoie la distance mise a l'echelle par la largeur de chaque ligne et la largeur retenue."""
    best=np.full(len(p),1e9); wd=np.ones(len(p)); tt=np.zeros(len(p))
    for nm,pts,w in lines:
        pts=np.asarray(pts,float); L=len(pts)-1
        for k,(a,b) in enumerate(zip(pts[:-1],pts[1:])):
            d=b-a; l2=float(d@d)+1e-12; t=np.clip(((p-a)@d)/l2,0,1); dist=np.linalg.norm(p-(a+np.outer(t,d)),axis=1); up=dist<best
            best=np.where(up,dist,best); wd=np.where(up,w*(1.0-0.55*((k+t)/L)),wd); tt=np.where(up,(k+t)/L,tt)
    return best,wd,tt
def amande(ax):
    s=(ax-OE['xi'])/(OE['xo']-OE['xi']); sc=np.clip(s,0,1); zc=OE['zi']+(OE['zo']-OE['zi'])*s
    sh=np.where(sc<OE['pk'],np.sin(0.5*np.pi*sc/OE['pk']),np.sin(0.5*np.pi*(1-sc)/(1-OE['pk'])))**0.75
    return s,zc,zc+OE['up']*sh,zc-OE['lo']*np.sin(np.pi*sc)**0.8
def peindre(res=2048,prefix='chr_fantassin_v6_tete'):
    t0=time.time(); L_=lambda k: np.load(W6+"\\bakes\\t6_%s.npy"%k).astype(np.float32)
    pos=L_('pos'); cov=pos.sum(2)>0.001; P3=(pos-0.5)/POS_S+POS_C; N3=L_('nobj')*2-1; ao=L_('ao')[...,0]; cu=L_('curv')[...,0]; ntan=L_('ntan')
    idx=np.where(cov); p=P3[idx].astype(np.float64); n=N3[idx].astype(np.float64); n/=np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-6); a=ao[idx].astype(np.float64); cv=cu[idx].astype(np.float64)
    x,y,z=p[:,0],p[:,1],p[:,2]; ax=np.abs(x); M=len(x); front=sst(-0.085,-0.105,y); st={}
    # ---------------- peau saine
    col=np.tile(np.array(PP['peau']),(M,1)); tone=fbm(p,70,3,3)-0.5; col*= (1+0.10*tone)[:,None]
    rouge=np.exp(-(((p-np.array([0,-0.158,1.648]))/0.012)**2).sum(1))*0.5+np.exp(-((np.c_[ax,y,z]-np.array([0.046,-0.115,1.640]))**2).sum(1)/0.016**2)*0.45+sst(0.072,0.082,ax)*sst(1.62,1.64,z)*sst(1.70,1.68,z)*0.5
    col+=rouge[:,None]*np.array([0.05,-0.035,-0.03])
    barbe=sst(1.632,1.612,z)*sst(-0.055,-0.08,y)*(1-np.exp(-((ax)/0.012)**2)*sst(1.59,1.60,z)*sst(1.622,1.612,z)*0)*sst(1.535,1.555,z)
    pts_b=sst(0.60,0.72,vnoise(p,2600,5)); col=col*(1-0.16*barbe[:,None])+0.16*barbe[:,None]*np.array([0.50,0.42,0.40]); col*=(1-0.10*barbe*pts_b)[:,None]
    # ombrage peint : occlusion, courbure, dessous des volumes
    s=np.clip(a,0,1)**1.35*(0.80+0.20*np.clip(n[:,2]*0.5+0.75,0,1))*np.clip(1+2.2*(cv-0.5),0.7,1.2); kl=np.array([-0.40,-0.62,0.67]); lam=np.clip(n@kl,0,1); s=np.clip(s*(0.86+0.14*lam),0,1.15)
    creux=np.exp(-(((np.c_[ax,y,z]-np.array([0.054,-0.085,1.618]))/np.array([0.016,0.03,0.020]))**2).sum(1)); s=s*(1-0.22*creux)*(1-0.12*sst(1.60,1.57,z)*sst(-0.11,-0.07,y))
    wsh=np.clip((1-s)*1.45,0,0.88); skin=col*(1-wsh[:,None])+np.array(PP['ombre'])*wsh[:,None]; skin*=np.clip(s,0.9,1.12)[:,None]**0.6
    rough=0.60-0.10*np.exp(-(ax/0.02)**2)*sst(1.63,1.66,z)+0.06*barbe; hgt=0.00003*(vnoise(p,2400,8)-0.5)+0.00004*(fbm(p,420,2,9)-0.5)-0.00004*barbe*pts_b
    # levres : ligne de bouche calee sur l'occlusion la plus forte
    zm0=1.6035; mb=(ax<0.004)&(y<-0.13)&(z>1.596)&(z<1.611)
    if mb.sum()>50: zm0=float(np.median(z[mb][a[mb]<=np.percentile(a[mb],6)]))
    mc=(np.abs(ax-0.022)<0.003)&(y<-0.12)&(z>1.592)&(z<1.611); zmc=float(np.median(z[mc][a[mc]<=np.percentile(a[mc],6)])) if mc.sum()>50 else zm0-0.002
    zm=zm0+(zmc-zm0)*(ax/0.022)**2+PP['lip_dz']; st['bouche']=(round(zm0,4),round(zmc,4)); dzl=z-zm; k_=np.clip(1-(ax/0.0255)**2,0,1)
    hu=0.0048*k_**0.6*(1-0.18*np.exp(-(ax/0.004)**2)); hl=0.0070*np.clip(1-(ax/0.0235)**2,0,1)**0.7
    ml=front*np.where(dzl>=0,sst(hu+0.0005,hu-0.0004,dzl),sst(hl+0.0006,hl-0.0005,-dzl))*(k_>0)*sst(-0.115,-0.125,y)
    lipc=np.array(PP['levres'])*(1+0.12*(fbm(p,[300,300,900],2,12)-0.5))[:,None]*np.where(dzl>=0,0.86,1.0)[:,None]; skin=skin*(1-0.62*ml[:,None])+lipc*np.clip(0.75+0.35*s,0,1.1)[:,None]*0.62*ml[:,None]
    ligne=front*sst(0.0006,0.0002,np.abs(dzl))*sst(0.0245,0.0215,ax)*sst(-0.115,-0.125,y); skin=skin*(1-0.5*ligne[:,None])+np.array([0.22,0.10,0.10])*0.5*ligne[:,None]; rough=rough*(1-ml)+0.42*ml
    # yeux : trait de cils, pli, cerne
    s_,zc,zU,zL=amande(ax); eyeband=(s_>-0.10)&(s_<1.16)&(y<-0.106)
    ep=0.0013*np.clip(0.45+1.6*np.clip(s_,0,1),0,1.5)*sst(-0.10,0.05,s_)*sst(1.16,1.0,s_); cils=eyeband*sst(-0.0006,-0.0001,z-zU)*sst(ep+0.0004,ep,z-zU)
    cils=np.maximum(cils,eyeband*(s_>0.9)*sst(0.0010,0.0004,np.abs(z-(zc+0.0006+(s_-1)*0.012)))*sst(1.16,1.0,s_))
    bas=eyeband*sst(0.0007,0.0002,np.abs(z-zL+0.0002))*sst(0.0,0.2,s_)*sst(1.05,0.9,s_)*0.45
    dedans=eyeband*(z<zU)*(z>zL)*(s_>0)*(s_<1); skin=skin*(1-0.45*dedans[:,None])+np.array([0.30,0.15,0.15])*0.45*dedans[:,None]
    pli=eyeband*sst(0.0005,0.002,z-zU)*sst(0.0065,0.003,z-zU)*0.22; cerne=eyeband*sst(-0.008,-0.002,z-zL)*sst(0.0,-0.001,z-zL)*0.12
    skin*=(1-pli-cerne)[:,None]; skin[:,2]+=cerne*0.03
    lin=np.clip(cils+bas,0,1); skin=skin*(1-0.9*lin[:,None])+np.array([0.07,0.04,0.045])*0.9*lin[:,None]
    # sourcils nets, bas, epais vers le nez
    dS,tS=seg_dist2(ax,z,PP['sourcil_pts']); ep_s=np.interp(tS,np.linspace(0,1,len(PP['sourcil_ep'])),PP['sourcil_ep'])*(1+0.30*(fbm(p,[1500,400,400],2,21)-0.5))
    brow=sst(ep_s+0.00035,ep_s-0.00015,dS)*sst(-0.092,-0.102,y)*(z>1.68); st['sourcil_px']=int((brow>0.5).sum())
    poil=0.75+0.25*sst(0.35,0.65,vnoise(p,[2200,600,500],23)); 
    # cicatrices (joue saine)
    cic=np.zeros(M)
    for (xa,za,xb_,zb_,w_) in ((-0.052,1.634,-0.041,1.619,0.00045),(-0.047,1.613,-0.0415,1.604,0.00035),(-0.060,1.660,-0.056,1.651,0.0003)):
        d_,t_=seg_dist2(x,z,[(xa,za),(xb_,zb_)]); cic=np.maximum(cic,sst(w_*2.2,w_*0.6,d_)*sst(-0.06,-0.08,y)*np.sin(np.pi*np.clip(t_,0.02,0.98))**0.5)
    skin=skin*(1-0.55*cic[:,None])+np.array([0.80,0.58,0.52])*0.55*cic[:,None]; hgt-=0.00012*cic
    # ---------------- cote consume : frontiere en ecailles (cellules), frange de cendre
    xb=np.interp(z,PP['xb_z'],PP['xb_x']); F1,F2,C=worley3c(p+0.004*(np.c_[fbm(p,60,2,31),fbm(p,60,2,32),fbm(p,60,2,33)]-0.5),1.0/PP['cell'],41)
    dpx=x-xb+0.055*(fbm(p,24,3,34)-0.5)+0.006*(fbm(p,150,2,35)-0.5)
    dcl=C[:,0]-np.interp(C[:,2],PP['xb_z'],PP['xb_x'])+0.055*(fbm(C,24,3,34)-0.5)+0.006*(fbm(C,150,2,35)-0.5)
    hc=hash3(np.floor(C[:,0]*7919).astype(np.int64),np.floor(C[:,1]*7919).astype(np.int64),np.floor(C[:,2]*7919).astype(np.int64),43)
    cons=(dcl>0)|((dcl>-0.009)&(hc>0.72))|((dcl>-0.020)&(hc>0.93)); cons&=~((dcl<0.006)&(hc<0.10)); cons=cons.astype(float)
    bord=sst(0.20,0.04,F2-F1); cendre=sst(-0.022,-0.001,dpx)*(1-cons); st['consume_pct']=round(float(cons.mean())*100,1)
    g=skin.mean(1,keepdims=True); skin=skin*(1-0.55*cendre[:,None])+(g*np.array([0.78,0.80,0.80]))*0.55*cendre[:,None]; skin*=(1-0.20*cendre*sst(0.45,0.7,fbm(p,300,2,36)))[:,None]
    v1,v2,_=worley3c(p+0.0012*(np.c_[fbm(p,220,2,51),fbm(p,220,2,52),fbm(p,220,2,53)]-0.5),1.0/PP['veine'],55); e=v2-v1
    garde=sst(0.38,0.58,fbm(p,55,2,56)); veine=sst(0.085,0.02,e)*(0.25+0.75*garde); veine_l=sst(0.30,0.02,e)
    F=json.load(open(W6+r"\fissures.json")); dF,wF,tF=dist_polys(p,F); wj=PP['eclair']*wF*(0.75+0.5*fbm(p,260,2,57)); coeur=sst(wj*1.6,wj*0.5,dF); halo=np.exp(-dF/(PP['halo']*np.sqrt(wF)))*wF
    de=np.linalg.norm(p-np.array([OE['ex'],OE['cy'],OE['ez']]),axis=1); lueur_oeil=np.exp(-(de/0.017)**2)
    prox=np.clip(halo*1.3+0.8*lueur_oeil,0,1)
    sombre=np.array([0.030,0.075,0.090])[None,:]*(0.75+0.9*fbm(p,95,3,58))[:,None]+np.array([0.02,0.07,0.075])[None,:]*hash3(np.floor(C[:,0]*5003).astype(np.int64),np.floor(C[:,1]*5003).astype(np.int64),np.floor(C[:,2]*5003).astype(np.int64),59)[:,None]
    grain=sst(0.58,0.74,vnoise(p,1700,60))*(0.25+0.75*fbm(p,70,2,61)); grain2=sst(0.66,0.80,vnoise(p,3400,62))
    cc=sombre+np.array([0.05,0.30,0.30])[None,:]*(grain*(0.10+0.75*prox)+0.4*grain2*prox)[:,None]
    cc=cc*np.clip(0.55+0.55*s,0,1.1)[:,None]; cc=cc*(1-0.80*bord[:,None])
    cc=cc*(1-0.8*veine[:,None])+np.array([0.10,0.52,0.52])*0.8*veine[:,None]
    cc+=np.array([0.05,0.34,0.34])[None,:]*np.clip(halo,0,1)[:,None]*0.55; cc=cc*(1-coeur[:,None])+np.array([0.74,1.0,0.96])*coeur[:,None]
    em=TEAL[None,:]*(0.16*veine*(0.4+0.6*prox)+0.34*np.clip(halo,0,1.2)+0.10*grain*prox+0.22*lueur_oeil)[:,None]+np.array([0.80,1.0,0.97])[None,:]*coeur[:,None]*1.0
    hc_=0.00028*sst(0.0,0.30,F2-F1)-0.00016*veine_l-0.00035*sst(wj*4,wj,dF)+0.00006*(grain-0.5)
    browc=np.where(cons[:,None]>0.5,np.array([0.012,0.045,0.050])[None,:],np.array(PP['sourcil'])[None,:]*poil[:,None])
    alb=skin*(1-cons[:,None])+cc*cons[:,None]; alb=alb*(1-brow[:,None])+browc*brow[:,None]
    lin_c=lin*cons; alb=alb*(1-0.5*lin_c[:,None])
    em=em*cons[:,None]*(1-0.85*brow[:,None]); hgt=hgt*(1-cons)+hc_*cons-0.00006*sst(0.02,0.0,np.abs(dcl))*0; rough=rough*(1-cons)+(0.84-0.45*np.clip(veine+coeur,0,1))*cons
    # cuir chevelu : racines peintes sous les cartes de cheveux (pas de crane nu entre les meches)
    hz=z-np.interp(y,[-0.14,-0.11,-0.07,-0.03,0.01,0.05,0.10],[1.752,1.745,1.722,1.702,1.655,1.615,1.600])+0.008*(fbm(p,[160,160,40],2,81)-0.5); mh=sst(-0.004,0.003,hz)
    hcol=np.array([0.085,0.050,0.045])[None,:]*(0.7+0.6*fbm(p,[900,900,120],2,82))[:,None]; alb=alb*(1-mh[:,None])+hcol*mh[:,None]; em=em*(1-mh[:,None]); rough=rough*(1-mh)+0.72*mh
    # ---------------- assemblage des cartes
    H=res; A=np.zeros((H,H,3)); E=np.zeros((H,H,3)); O=np.zeros((H,H,3)); HG=np.zeros((H,H))
    A[idx]=np.clip(alb,0,1); E[idx]=np.clip(em,0,1); O[idx]=np.c_[np.clip(a,0,1),np.clip(rough,0.05,1),np.zeros(M)]; HG[idx]=hgt
    NM=normal_from_height(HG,P3.astype(np.float64),cov,ntan.astype(np.float64),cov); NM[~cov]=np.array([0.5,0.5,1.0])
    A=pad_img(A,cov); E=pad_img(E,cov,4); O=pad_img(O,cov); NM=pad_img(NM,cov)
    # ---------------- yeux (disques reserves en bas de la carte)
    vv,uu=np.mgrid[0:H,0:H]; uu=(uu+0.5)/H; vv=(vv+0.5)/H; r=EYE_UV['r']
    for sd in ('L','R'):
        cu_,cv_=EYE_UV[sd]; dx=(uu-cu_)/r; dy=(vv-cv_)/r; rho=np.hypot(dx,dy); m=rho<1.12; th=np.arctan2(dy,dx); ri=math.sin(math.radians(29)); rp=math.sin(math.radians(10.5))
        q=np.c_[dx[m]*40,dy[m]*40,np.zeros(m.sum())+(3 if sd=='L' else 7)]; stries=fbm(np.c_[th[m]*9,rho[m]*5,np.zeros(m.sum())],1.0,3,71); rh=rho[m]
        iris=sst(ri+0.012,ri-0.012,rh); limbe=sst(ri*0.72,ri*0.98,rh)*iris; pup=sst(rp+0.01,rp-0.01,rh)
        if sd=='R':
            scl=np.array([0.78,0.73,0.69])[None,:]*(1-0.35*sst(0.45,1.0,rh))[:,None]*(1-0.25*sst(0.0,0.6,dy[m]))[:,None]; scl[:,0]+=0.05*sst(0.6,1.0,rh)
            ic=np.array([0.17,0.25,0.27])[None,:]*(0.65+0.8*stries)[:,None]; ic=ic*(1-0.75*limbe[:,None])+np.array([0.03,0.045,0.05])*0.75*limbe[:,None]
            c_=scl*(1-iris[:,None])+ic*iris[:,None]; c_=c_*(1-pup[:,None])+np.array([0.012,0.012,0.014])*pup[:,None]
            refl=sst(0.055,0.03,np.hypot(dx[m]+0.11,dy[m]-0.14)); c_=c_*(1-refl[:,None])+refl[:,None]; e_=np.zeros_like(c_); rg=np.full(m.sum(),0.16)
        else:
            scl=np.array([0.025,0.10,0.115])[None,:]*(1+0.6*sst(1.0,0.4,rh))[:,None]
            ic=np.array([0.16,0.86,0.78])[None,:]*(0.55+0.9*stries)[:,None]; ic=ic*(1-0.7*limbe[:,None])+np.array([0.02,0.20,0.21])*0.7*limbe[:,None]
            coeur_=sst(rp*1.9,rp*0.4,rh); c_=scl*(1-iris[:,None])+ic*iris[:,None]; c_=c_*(1-coeur_[:,None])+np.array([0.86,1.0,0.98])*coeur_[:,None]
            e_=TEAL[None,:]*(iris*(0.50+0.6*stries)*(1-0.6*limbe)+0.10*sst(1.0,ri,rh)*(1-iris))[:,None]+np.array([0.85,1.0,0.98])[None,:]*coeur_[:,None]; rg=np.full(m.sum(),0.22)
        A[m]=np.clip(c_,0,1); E[m]=np.clip(e_,0,1); O[m]=np.c_[np.ones(m.sum()),rg,np.zeros(m.sum())]; NM[m]=np.array([0.5,0.5,1.0])
    os.makedirs(W6+r"\livraison",exist_ok=True); T={}
    for k,arr,srgb in (('albedo',A,True),('normal',NM,False),('orm',O,False),('emission',E,True)):
        nm=prefix+'_'+k; im=bpy.data.images.get(nm)
        if im: bpy.data.images.remove(im)
        im=bpy.data.images.new(nm,H,H,alpha=False); im.colorspace_settings.name='sRGB' if srgb else 'Non-Color'; b=np.ones((H,H,4),dtype=np.float32); b[...,:3]=arr; im.pixels.foreach_set(b.ravel()); im.filepath_raw=W6+"\\livraison\\"+nm+".png"; im.file_format='PNG'; im.save(); T[k]=im
    st['s']=round(time.time()-t0,1); st['emission_pct']=round(float((E.max(2)>0.25).mean())*100,2); json.dump(st,open(W6+r"\peinture_stats.json",'w')); return st
def materiau(prefix='chr_fantassin_v6_tete',name='Tete6',emis=2.6):
    mat=bpy.data.materials.get(name) or bpy.data.materials.new(name); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0])
    def tex(k,srgb):
        im=bpy.data.images.get(prefix+'_'+k) or bpy.data.images.load(W6+"\\livraison\\"+prefix+'_'+k+".png"); im.colorspace_settings.name='sRGB' if srgb else 'Non-Color'; n=nt.nodes.new('ShaderNodeTexImage'); n.image=im; return n
    ta=tex('albedo',True); nt.links.new(ta.outputs[0],b.inputs['Base Color']); to=tex('orm',False); sep=nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(to.outputs[0],sep.inputs[0]); nt.links.new(sep.outputs[1],b.inputs['Roughness'])
    tn=tex('normal',False); nm=nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(tn.outputs[0],nm.inputs['Color']); nt.links.new(nm.outputs[0],b.inputs['Normal'])
    te=tex('emission',True); nt.links.new(te.outputs[0],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=emis; b.inputs['Specular IOR Level'].default_value=0.35; return mat
