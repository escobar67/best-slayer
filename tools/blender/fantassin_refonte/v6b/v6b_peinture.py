
# ================= v6 : peinture de la tete (albedo, normale, ORM, emission) a partir des cuissons du sculpt
import bpy,os,json,math,time
import numpy as np
W6=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v6b"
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

PP.update(peau=(0.63,0.445,0.385),ombre=(0.24,0.13,0.12),levre_sup=(0.44,0.27,0.25),levre_inf=(0.55,0.36,0.33),sourcil=(0.065,0.045,0.042),
        sourcil_pts=[(0.0065,1.6840),(0.016,1.6872),(0.028,1.6918),(0.040,1.6965),(0.050,1.7005),(0.057,1.6995)],sourcil_ep=[0.0028,0.0043,0.0046,0.0039,0.0025,0.0008],
        xb_z=[1.44,1.47,1.52,1.56,1.587,1.595,1.614,1.627,1.635,1.650,1.660,1.678,1.686,1.702,1.731,1.760,1.79],xb_x=[-0.035,-0.030,-0.018,-0.008,0.004,0.0135,0.0195,0.0239,0.0172,0.0134,0.0119,0.0105,0.010,0.008,0.0066,0.0086,0.006],
        cell=0.0072,veine=0.0030,eclair=0.00055,halo=0.0036,relief=0.00075)
MB=dict(W=0.0235,z0=1.6245,coin=0.0018,tub=0.0008,hu=0.0080,hl=0.0092,asym=0.0010)
NOIRES=json.load(open(W6+r'\noires.json')) if os.path.exists(W6+r'\noires.json') else []
def _fente():
    F=json.load(open(W6+r"\fente.json")); T={}
    for k,d in F.items():
        xs=np.array(d['x']); ok=np.array([t is not None for t in d['top']]); top=np.array([t if t is not None else 0 for t in d['top']],float); bot=np.array([t if t is not None else 0 for t in d['bot']],float)
        x0,x1=xs[ok].min(),xs[ok].max(); mid=(top+bot)/2; T[k]=(xs[ok],top[ok],bot[ok],x0,x1)
    return T
def amande(x):
    """Fente reelle des paupieres (mesuree par rayons sur le sculpt) : abscisse reduite s, milieu, bord haut, bord bas."""
    T=_fente(); ax=np.abs(x); s=np.zeros(len(x)); zU=np.zeros(len(x)); zL=np.zeros(len(x))
    for k,sg in (('L',1),('R',-1)):
        xs,top,bot,x0,x1=T[k]; m=(x*sg)>=0; s[m]=(ax[m]-x0)/(x1-x0); zU[m]=np.interp(ax[m],xs,top); zL[m]=np.interp(ax[m],xs,bot)
        e0=(top[0]+bot[0])/2; e1=(top[-1]+bot[-1])/2; out0=m&(s<0); out1=m&(s>1); zU[out0]=e0; zL[out0]=e0; zU[out1]=e1+(s[out1]-1)*0.010; zL[out1]=zU[out1]
    return s,(zU+zL)/2,zU,zL
def peindre(res=2048,prefix='chr_fantassin_v6b_tete'):
    t0=time.time(); L_=lambda k: np.load(W6+"\\bakes\\t6_%s.npy"%k).astype(np.float32)
    pos=L_('pos'); cov=pos.sum(2)>0.001; P3=(pos-0.5)/POS_S+POS_C; N3=L_('nobj')*2-1; ao=L_('ao')[...,0]; cu=L_('curv')[...,0]; ntan=L_('ntan')
    idx=np.where(cov); p=P3[idx].astype(np.float64); n=N3[idx].astype(np.float64); n/=np.maximum(np.linalg.norm(n,axis=1,keepdims=True),1e-6); a=ao[idx].astype(np.float64); cv=cu[idx].astype(np.float64)
    x,y,z=p[:,0],p[:,1],p[:,2]; ax=np.abs(x); M=len(x); front=sst(-0.085,-0.105,y); st={}
    # bande de la ligne des levres : la cuisson y est bruitee (ancienne fente de bouche du maillage de base), on la neutralise et la ligne est peinte
    sl0=x/MB['W']; zl0=MB['z0']-MB['coin']*np.clip(np.abs(sl0),0,1.3)**1.6-MB['tub']*np.exp(-(sl0/0.18)**2)-MB['asym']*np.clip(-sl0,0,1.3)
    wbm=sst(0.0075,0.0045,np.abs(z-zl0))*sst(1.30,1.12,np.abs(sl0))*sst(-0.105,-0.118,y); a=a*(1-wbm)+0.84*wbm; cv=cv*(1-wbm)+0.5*wbm
    nt_=ntan[idx].astype(np.float64); nt_=nt_*(1-wbm[:,None])+np.array([0.5,0.5,1.0])[None,:]*wbm[:,None]; ntan[idx]=nt_.astype(ntan.dtype); st['bande_levres_px']=int((wbm>0.5).sum())
    # ---------------- peau saine : teinte, rougeurs discretes, barbe naissante
    col=np.tile(np.array(PP['peau']),(M,1)); tone=fbm(p,70,3,3)-0.5; col*= (1+0.17*tone)[:,None]; col[:,0]+=0.035*(fbm(p,38,2,4)-0.5); col[:,1]+=0.020*(fbm(p,52,2,6)-0.5); col*=(1+0.07*(vnoise(p,1500,7)-0.5))[:,None]; tach=sst(0.70,0.82,vnoise(p,520,13))*0.10; col*=(1-tach)[:,None]
    rouge=np.exp(-(((p-np.array([0,-0.156,1.652]))/0.011)**2).sum(1))*0.45+np.exp(-((np.c_[ax,y,z]-np.array([0.046,-0.115,1.648]))**2).sum(1)/0.016**2)*0.18+sst(0.072,0.082,ax)*sst(1.62,1.64,z)*sst(1.70,1.68,z)*0.5
    col+=rouge[:,None]*np.array([0.05,-0.035,-0.03])
    barbe=sst(1.640,1.622,z)*sst(-0.050,-0.08,y)*sst(1.560,1.580,z)*(1-0.6*np.exp(-(ax/0.030)**2)*sst(1.612,1.618,z)*sst(1.640,1.634,z))
    pts_b=sst(0.55,0.70,vnoise(p,2600,5)); col=col*(1-0.26*barbe[:,None])+0.26*barbe[:,None]*np.array([0.40,0.33,0.32]); col*=(1-0.16*barbe*pts_b)[:,None]
    # ombrage peint : occlusion, courbure, creux des joues, orbites, sillon nez-bouche (visage adulte, fatigue)
    s=np.clip(a,0,1)**1.35*(0.80+0.20*np.clip(n[:,2]*0.5+0.75,0,1))*np.clip(1+2.2*(cv-0.5),0.7,1.2); kl=np.array([-0.40,-0.62,0.67]); lam=np.clip(n@kl,0,1); s=np.clip(s*(0.86+0.14*lam),0,1.15)
    creux=np.exp(-(((np.c_[ax,y,z]-np.array([0.050,-0.088,1.628]))/np.array([0.015,0.03,0.017]))**2).sum(1)); s=s*(1-0.34*creux)*(1-0.14*sst(1.612,1.590,z)*sst(-0.11,-0.07,y))
    pli_nb=np.exp(-((ax-(0.021+(1.645-z)*0.55))/0.0035)**2)*sst(1.650,1.642,z)*sst(1.616,1.626,z)*front; s=s*(1-0.22*pli_nb)
    orb=np.exp(-(((np.c_[ax,z]-np.array([0.031,1.680]))/np.array([0.019,0.010]))**2).sum(1))*sst(-0.095,-0.108,y); s=s*(1-0.42*orb)
    rides=np.exp(-((ax-0.0062-0.002*(z-1.690)/0.014)/0.0011)**2)*sst(1.686,1.691,z)*sst(1.707,1.700,z)*front
    rides=np.maximum(rides,0.55*np.exp(-((z-(1.7165+0.0015*np.sin(x*140)))/0.0010)**2)*sst(0.040,0.026,ax)*front)
    rides=np.maximum(rides,0.5*np.exp(-((z-(1.7285+0.0012*np.sin(x*120+1.0)))/0.0010)**2)*sst(0.036,0.022,ax)*front)
    s=s*(1-0.30*rides)
    wsh=np.clip((1-s)*1.45,0,0.90); skin=col*(1-wsh[:,None])+np.array(PP['ombre'])*wsh[:,None]; skin*=np.clip(s,0.9,1.12)[:,None]**0.6
    rough=0.60-0.10*np.exp(-(ax/0.02)**2)*sst(1.64,1.66,z)+0.06*barbe; hgt=0.00012*(vnoise(p,2400,8)-0.5)+0.00014*(fbm(p,420,2,9)-0.5)+0.00010*(fbm(p,[1100,1100,260],2,14)-0.5)-0.00010*barbe*pts_b
    hgt-=0.00040*rides
    # levres : memes courbes que le sculpt (ligne en M, coins, hauteurs)
    sl=x/MB['W']; al=np.abs(sl); zl=MB['z0']-MB['coin']*np.clip(al,0,1.3)**1.6-MB['tub']*np.exp(-(sl/0.18)**2)-MB['asym']*np.clip(-sl,0,1.3); dzl=z-zl
    k_=np.clip(1-np.clip(al,0,1)**2.2,0,1)**0.5; bow=np.exp(-((al-0.25)/0.2)**2)-0.5*np.exp(-(sl/0.12)**2); hu=MB['hu']*k_*(0.82+0.22*bow); hl=MB['hl']*np.clip(1-np.clip(al,0,1)**2,0,1)**0.8
    ml=front*np.where(dzl>=0,sst(hu+0.0002,hu-0.0010,dzl),sst(hl+0.0002,hl-0.0012,-dzl))*(al<1.0)*sst(-0.105,-0.118,y)
    lipc=np.where((dzl>=0)[:,None],np.array(PP['levre_sup'])[None,:],np.array(PP['levre_inf'])[None,:])*(1+0.12*(fbm(p,[300,300,900],2,12)-0.5))[:,None]
    lipc=lipc*(1+0.22*np.exp(-((-dzl-hl*0.45)/0.0022)**2)*(dzl<0)*np.exp(-(sl/0.6)**2))[:,None]
    skin=skin*(1-0.80*ml[:,None])+lipc*np.clip(0.80+0.30*s,0,1.1)[:,None]*0.80*ml[:,None]
    ligne=front*sst(0.0008,0.0002,np.abs(dzl))*sst(1.05,0.92,al)*sst(-0.105,-0.118,y); skin=skin*(1-0.75*ligne[:,None])+np.array([0.13,0.06,0.06])*0.75*ligne[:,None]; hgt-=0.00045*np.exp(-(dzl/0.0010)**2)*sst(1.05,0.92,al)*front; hgt+=0.00030*ml*np.sin(np.pi*np.clip(np.where(dzl>=0,dzl/np.maximum(hu,1e-5),-dzl/np.maximum(hl,1e-5)),0,1)); rough=rough*(1-ml)+0.42*ml
    coinb=np.zeros(M)
    for sg in (1,-1): coinb=np.maximum(coinb,np.exp(-(((x-sg*MB['W']*1.04)/0.0035)**2+((z-(MB['z0']-MB['coin']-0.0012))/0.0045)**2)))
    skin*=(1-0.35*coinb*front)[:,None]
    # yeux : trait de cils epais, pli, cerne marque
    s_,zc,zU,zL=amande(x); eyeband=(s_>-0.12)&(s_<1.25)&(y<-0.104)
    ep=0.0017*np.clip(0.55+1.2*np.clip(s_,0,1),0,1.6)*sst(-0.12,0.05,s_)*sst(1.25,1.0,s_); cils=eyeband*sst(-0.0006,0.0,z-zU)*sst(ep+0.0005,ep,z-zU)
    bas=eyeband*sst(0.0009,0.0002,np.abs(z-zL+0.0003))*sst(0.0,0.2,s_)*sst(1.08,0.9,s_)*0.6
    dedans=eyeband*(z<zU)*(z>zL)*(s_>0)*(s_<1); skin=skin*(1-0.45*dedans[:,None])+np.array([0.30,0.15,0.15])*0.45*dedans[:,None]
    pli=eyeband*sst(0.0010,0.0028,z-zU)*sst(0.0075,0.0035,z-zU)*0.30; cerne=eyeband*sst(-0.011,-0.003,z-zL)*sst(0.0005,-0.0012,z-zL)*sst(-0.12,0.15,s_)*sst(1.2,0.8,s_)*0.34
    skin*=(1-pli-cerne)[:,None]; skin[:,2]+=cerne*0.035; skin[:,0]+=cerne*0.015
    lin=np.clip(cils+bas,0,1); skin=skin*(1-0.92*lin[:,None])+np.array([0.055,0.035,0.04])*0.92*lin[:,None]
    # sourcils : epais, bas, fronces (montent vers la tempe)
    dS,tS=seg_dist2(ax,z,PP['sourcil_pts']); ep_s=np.interp(tS,np.linspace(0,1,len(PP['sourcil_ep'])),PP['sourcil_ep'])*(1+0.34*(fbm(p,[1500,400,400],2,21)-0.5))
    brow=sst(ep_s+0.0009,ep_s-0.0011,dS*(1+0.5*(vnoise(p,[2600,700,500],24)-0.5)))*sst(-0.090,-0.100,y)*(z>1.675); st['sourcil_px']=int((brow>0.5).sum())
    poil=0.70+0.30*sst(0.35,0.65,vnoise(p,[2200,600,500],23))
    # cicatrices (joue saine) et fines fissures sombres pres de la frontiere
    cic=np.zeros(M)
    for (xa,za,xb_,zb_,w_) in ((-0.050,1.648,-0.040,1.629,0.00055),(-0.047,1.6266,-0.0415,1.6196,0.0004),(-0.060,1.6633,-0.056,1.6563,0.0003)):
        d_,t_=seg_dist2(x,z,[(xa,za),(xb_,zb_)]); cic=np.maximum(cic,sst(w_*2.2,w_*0.6,d_)*sst(-0.06,-0.08,y)*np.sin(np.pi*np.clip(t_,0.02,0.98))**0.5)
    skin=skin*(1-0.32*cic[:,None])+np.array([0.80,0.58,0.52])*0.32*cic[:,None]; hgt-=0.00014*cic
    # ---------------- cote consume : frontiere en dents et en ecailles, bord brule, cendre
    xb=np.interp(z,PP['xb_z'],PP['xb_x'])
    def front_d(q):
        xq=q[:,0]; zq=q[:,2]; u=zq/0.0125+0.9*(fbm(q,45,2,37)-0.5); tri=np.abs((u%1.0)-0.5)*2; amp=0.35+1.3*fbm(q,28,2,38)
        return xq-(np.interp(zq,PP['xb_z'],PP['xb_x'])-0.0105*amp*tri**1.5+0.004)+0.016*(fbm(q,30,3,34)-0.5)+0.004*(fbm(q,150,2,35)-0.5)
    F1,F2,C=worley3c(p+0.004*(np.c_[fbm(p,60,2,31),fbm(p,60,2,32),fbm(p,60,2,33)]-0.5),1.0/PP['cell'],41)
    dpx=front_d(p); dcl=front_d(C)
    hc=hash3(np.floor(C[:,0]*7919).astype(np.int64),np.floor(C[:,1]*7919).astype(np.int64),np.floor(C[:,2]*7919).astype(np.int64),43)
    cons=(dcl>0)|((dcl>-0.007)&(hc>0.70))|((dcl>-0.016)&(hc>0.94)); cons&=~((dcl<0.005)&(hc<0.12)); cons=cons.astype(float)
    bord=sst(0.17,0.03,F2-F1); cendre=sst(-0.020,-0.001,dpx)*(1-cons); st['consume_pct']=round(float(cons.mean())*100,1)
    g=skin.mean(1,keepdims=True); skin=skin*(1-0.60*cendre[:,None])+(g*np.array([0.80,0.80,0.80]))*0.60*cendre[:,None]; skin*=(1-0.22*cendre*sst(0.45,0.7,fbm(p,300,2,36)))[:,None]
    mouch=sst(0.70,0.80,vnoise(p,900,39))*cendre; skin=skin*(1-0.55*mouch[:,None])+np.array([0.05,0.11,0.13])*0.55*mouch[:,None]
    brule=sst(-0.0050,-0.0003,dpx)*(1-cons)*(0.45+0.55*fbm(p,200,2,40)); skin=skin*(1-0.72*brule[:,None])+np.array([0.085,0.060,0.058])*0.72*brule[:,None]; hgt-=0.00018*brule
    dN=np.full(M,1e9)
    for ln in NOIRES:
        dN=np.minimum(dN,dist_polys(p,[('n',ln,1.0)])[0])
    noire=sst(0.0006,0.0002,dN*(0.8+0.5*fbm(p,300,2,44)))*(1-cons); skin=skin*(1-0.85*noire[:,None]); hgt-=0.00030*noire
    v1,v2,_=worley3c(p+0.0012*(np.c_[fbm(p,220,2,51),fbm(p,220,2,52),fbm(p,220,2,53)]-0.5),1.0/PP['veine'],55); e=v2-v1
    F=json.load(open(W6+r"\fissures.json")); dF,wF,tF=dist_polys(p,F); wj=PP['eclair']*wF*(0.75+0.5*fbm(p,260,2,57)); coeur=sst(wj*1.6,wj*0.5,dF); halo=np.exp(-dF/(PP['halo']*np.sqrt(wF)))*wF
    de=np.linalg.norm(p-np.array([OE['ex'],OE['cy'],OE['ez']]),axis=1); lueur_oeil=np.exp(-(de/0.0145)**2)
    prox=np.clip(np.exp(-dF/0.011)*0.9+0.55*lueur_oeil,0,1); garde=sst(0.35,0.60,fbm(p,55,2,56))
    veine=sst(0.060,0.012,e)*(0.12+0.88*np.maximum(prox,0.35*garde)); veine_l=sst(0.22,0.02,e)
    hcell=hash3(np.floor(C[:,0]*5003).astype(np.int64),np.floor(C[:,1]*5003).astype(np.int64),np.floor(C[:,2]*5003).astype(np.int64),59)
    sombre=np.array([0.022,0.095,0.125])[None,:]*(0.55+0.9*fbm(p,95,3,58))[:,None]+np.array([0.010,0.050,0.060])[None,:]*hcell[:,None]
    grain=sst(0.60,0.76,vnoise(p,1700,60))*(0.25+0.75*fbm(p,70,2,61))
    cc=sombre+np.array([0.04,0.22,0.23])[None,:]*(grain*0.22*prox)[:,None]
    orbc=np.exp(-(de/0.027)**2)*(1-np.exp(-(de/0.012)**2)); cc=cc*(1-0.78*orbc[:,None])
    cc=cc*np.clip(0.50+0.60*s,0,1.1)[:,None]; cc=cc*(1-0.86*bord[:,None])
    cc=cc*(1-0.85*veine[:,None])+np.array([0.07,0.50,0.52])*0.85*veine[:,None]
    cc+=np.array([0.04,0.36,0.37])[None,:]*np.clip(halo,0,1)[:,None]*0.60; cc=cc*(1-coeur[:,None])+np.array([0.40,0.98,0.94])*coeur[:,None]
    em=TEAL[None,:]*(0.30*veine*prox+0.36*np.clip(halo,0,1.2)+0.30*lueur_oeil)[:,None]+np.array([0.35,1.0,0.95])[None,:]*coeur[:,None]*0.9
    hc_=PP['relief']*sst(0.0,0.26,F2-F1)*(0.6+0.8*hcell)-0.00022*veine_l-0.00060*sst(wj*4,wj,dF)+0.00010*(grain-0.5)+0.00020*(fbm(p,260,2,63)-0.5)
    browc=np.where(cons[:,None]>0.5,np.array([0.010,0.035,0.040])[None,:],np.array(PP['sourcil'])[None,:]*poil[:,None])
    alb=skin*(1-cons[:,None])+cc*cons[:,None]; alb=alb*(1-brow[:,None])+browc*brow[:,None]
    lin_c=lin*cons; alb=alb*(1-0.5*lin_c[:,None])
    em=em*cons[:,None]*(1-0.85*brow[:,None]); hgt=hgt*(1-cons)+hc_*cons; rough=rough*(1-cons)+(0.86-0.45*np.clip(veine+coeur,0,1))*cons
    # cuir chevelu : racines peintes sous les meches
    hz=z-np.interp(y,[-0.14,-0.11,-0.07,-0.03,0.01,0.05,0.10],[1.752,1.745,1.722,1.702,1.655,1.615,1.600])+0.008*(fbm(p,[160,160,40],2,81)-0.5); mh=sst(-0.003,0.014,hz)*(0.80+0.20*sst(0.4,0.6,vnoise(p,1800,83)))
    hcol=np.array([0.075,0.048,0.045])[None,:]*(0.7+0.6*fbm(p,[900,900,120],2,82))[:,None]; alb=alb*(1-mh[:,None])+hcol*mh[:,None]; em=em*(1-mh[:,None]); rough=rough*(1-mh)+0.72*mh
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
            scl=np.array([0.60,0.55,0.52])[None,:]*(1-0.35*sst(0.45,1.0,rh))[:,None]*(1-0.25*sst(0.0,0.6,dy[m]))[:,None]; scl[:,0]+=0.05*sst(0.6,1.0,rh)
            ic=np.array([0.22,0.19,0.17])[None,:]*(0.65+0.8*stries)[:,None]; ic=ic*(1-0.75*limbe[:,None])+np.array([0.03,0.045,0.05])*0.75*limbe[:,None]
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
def materiau(prefix='chr_fantassin_v6b_tete',name='Tete6b',emis=1.8):
    mat=bpy.data.materials.get(name) or bpy.data.materials.new(name); mat.use_nodes=True; nt=mat.node_tree; nt.nodes.clear()
    out=nt.nodes.new('ShaderNodeOutputMaterial'); b=nt.nodes.new('ShaderNodeBsdfPrincipled'); nt.links.new(b.outputs[0],out.inputs[0])
    def tex(k,srgb):
        im=bpy.data.images.get(prefix+'_'+k) or bpy.data.images.load(W6+"\\livraison\\"+prefix+'_'+k+".png"); im.colorspace_settings.name='sRGB' if srgb else 'Non-Color'; n=nt.nodes.new('ShaderNodeTexImage'); n.image=im; return n
    ta=tex('albedo',True); nt.links.new(ta.outputs[0],b.inputs['Base Color']); to=tex('orm',False); sep=nt.nodes.new('ShaderNodeSeparateColor'); nt.links.new(to.outputs[0],sep.inputs[0]); nt.links.new(sep.outputs[1],b.inputs['Roughness'])
    tn=tex('normal',False); nm=nt.nodes.new('ShaderNodeNormalMap'); nt.links.new(tn.outputs[0],nm.inputs['Color']); nt.links.new(nm.outputs[0],b.inputs['Normal'])
    te=tex('emission',True); nt.links.new(te.outputs[0],b.inputs['Emission Color']); b.inputs['Emission Strength'].default_value=emis; b.inputs['Specular IOR Level'].default_value=0.35; return mat
