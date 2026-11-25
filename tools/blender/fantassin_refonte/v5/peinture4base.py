
import numpy as np, os, math
W=r"C:\Users\escoj\Documents\best-slayer\.scratch\fantassin-v5"
RES=2048
MATS=['peau','tunique','pantalon','jupe','cuir_brun','cuir_noir','botte','semelle','laiton','pierre','cape','bandage','cheveux','oeil']
TEAL=np.array([64,242,217])/255.0
def load(n): return np.load(W+"\\bakes\\"+n+".npy")
def sst(a,b,x):
    t=np.clip((x-a)/(b-a+1e-12),0,1); return t*t*(3-2*t)
def _h(h):
    h=h & 0xFFFFFFFF; h=((h^(h>>13))*1274126177) & 0xFFFFFFFF; h=h^(h>>16); return (h & 0xFFFFFF)/float(0x1000000)
def hash2(ix,iy,seed=0): return _h(ix.astype(np.int64)*374761393+iy.astype(np.int64)*668265263+seed*1442695041)
def hash3(ix,iy,iz,seed=0): return _h(ix.astype(np.int64)*374761393+iy.astype(np.int64)*668265263+iz.astype(np.int64)*2147483647+seed*1442695041)
def vnoise(p,f,seed=0):
    q=p*np.asarray(f); i=np.floor(q).astype(np.int64); t=q-i; t=t*t*(3-2*t); acc=0
    for dx in (0,1):
        wx=t[:,0] if dx else 1-t[:,0]
        for dy in (0,1):
            wy=t[:,1] if dy else 1-t[:,1]
            for dz in (0,1):
                wz=t[:,2] if dz else 1-t[:,2]
                acc=acc+wx*wy*wz*hash3(i[:,0]+dx,i[:,1]+dy,i[:,2]+dz,seed)
    return acc
def fbm(p,f,octv=3,seed=0):
    a=0; amp=0.5; tot=0; f=np.asarray(f,dtype=float)*np.ones(3)
    for o in range(octv): a=a+amp*vnoise(p,f*(2**o),seed+o*17); tot+=amp; amp*=0.5
    return a/tot
def worley2(u,v,seed=0,period_v=None):
    iu=np.floor(u).astype(np.int64); iv=np.floor(v).astype(np.int64)
    F1=np.full(u.shape,9.0); F2=np.full(u.shape,9.0); cid=np.zeros(u.shape)
    for du in (-1,0,1):
        for dv in (-1,0,1):
            cu=iu+du; cv=iv+dv; hv=cv if period_v is None else np.mod(cv,period_v)
            px=cu+hash2(cu,hv,seed); py=cv+hash2(cu,hv,seed+7); d=np.hypot(u-px,v-py)
            up=d<F1; F2=np.where(up,F1,np.minimum(F2,d)); cid=np.where(up,hash2(cu,hv,seed+13),cid); F1=np.where(up,d,F1)
    return F1,F2,cid
def worley3(p,f,seed=0):
    q=p*f; i=np.floor(q).astype(np.int64); F1=np.full(len(p),9.0); F2=np.full(len(p),9.0)
    for dx in (-1,0,1):
        for dy in (-1,0,1):
            for dz in (-1,0,1):
                c=i+np.array([dx,dy,dz]); o=np.c_[hash3(c[:,0],c[:,1],c[:,2],seed),hash3(c[:,0],c[:,1],c[:,2],seed+5),hash3(c[:,0],c[:,1],c[:,2],seed+9)]
                d=np.linalg.norm(q-(c+o),axis=1); up=d<F1; F2=np.where(up,F1,np.minimum(F2,d)); F1=np.where(up,d,F1)
    return F1,F2
def polyline_param(P,pts,ref=(0,1,0)):
    """s (m) le long de la polyligne, angle autour, distance a l'axe."""
    pts=np.asarray(pts,float); best=np.full(len(P),1e9); S=np.zeros(len(P)); TH=np.zeros(len(P)); cum=0
    for a,b in zip(pts[:-1],pts[1:]):
        d=b-a; L=np.linalg.norm(d); d=d/L; t=np.clip((P-a)@d,0,L); c=a+np.outer(t,d); r=P-c; dist=np.linalg.norm(r,axis=1)
        e1=np.cross(d,ref); e1/=np.linalg.norm(e1); e2=np.cross(d,e1)
        th=np.arctan2(r@e2,r@e1); up=dist<best
        S=np.where(up,cum+t,S); TH=np.where(up,th,TH); best=np.where(up,dist,best); cum+=L
    return S,TH,best
def seg_dist2(x,z,pts):
    best=np.full(x.shape,1e9); T=np.zeros(x.shape); n=len(pts)-1
    for k,(a,b) in enumerate(zip(pts[:-1],pts[1:])):
        dx,dz=b[0]-a[0],b[1]-a[1]; L2=dx*dx+dz*dz; t=np.clip(((x-a[0])*dx+(z-a[1])*dz)/L2,0,1)
        d=np.hypot(x-(a[0]+t*dx),z-(a[1]+t*dz)); up=d<best; best=np.where(up,d,best); T=np.where(up,(k+t)/n,T)
    return best,T
def cracks(u,v,P,seed,w=0.08,keep=(0.45,0.6),lowf=7,warp=0.35,period=None):
    """Fissures: aretes de Voronoi deformees; keep=(a,b) ne garde que les zones ou un bruit basse frequence depasse le seuil."""
    wu=(fbm(P,23,2,seed+31)-0.5)*2*warp; wv=(fbm(P,23,2,seed+47)-0.5)*2*warp
    F1,F2,_=worley2(u+wu,v+wv,seed=seed,period_v=period); e=F2-F1
    k=1.0 if keep is None else sst(keep[0],keep[1],fbm(P,lowf,2,seed+71))
    wv_=w*(0.6+0.8*fbm(P,40,2,seed+83))
    return sst(wv_,wv_*0.25,e)*k, sst(wv_*4,wv_*0.5,e)*k
def paint(params):
    pos=load('bk_pos')[...,:3].astype(np.float64); mid=np.rint(load('bk_mid')[...,0]*32).astype(int)
    ao=np.clip(load('bk_ao')[...,0],0,1).astype(np.float64); nobj=load('bk_nobj')[...,:3].astype(np.float64)*2-1; ntan=load('bk_ntan')[...,:3].astype(np.float64)
    alb=np.zeros((RES,RES,3)); rough=np.full((RES,RES),0.8); metal=np.zeros((RES,RES)); emis=np.zeros((RES,RES,3)); hgt=np.zeros((RES,RES)); nrm=np.zeros((RES,RES,3)); nrm[...,2]=1.0
    def M(name): return mid==(MATS.index(name)+1)
    col=lambda r,g,b: np.array([r,g,b],float)
    # ------------------------------------------------ peau (v5 : jeune adulte, teintes variees, croute consumee comme la planche)
    m=M('peau'); P=pos[m]; x,y,z=P[:,0],P[:,1],P[:,2]; N=len(P)
    c=np.tile(col(0.735,0.525,0.425),(N,1))
    n1=fbm(P,40,3,1); n2=fbm(P,9,2,2); c*= (0.95+0.10*n1)[:,None]
    c=c*(1+np.outer(n2-0.5,np.array([0.10,0.0,-0.08])))                    # plages plus chaudes / plus froides
    red=col(0.86,0.44,0.40)
    head=z>1.535
    blush=head*sst(0.050,0.012,np.abs(np.abs(x)-0.047))*sst(0.034,0.0,np.abs(z-1.630))*(y<-0.085)*0.26
    nose=head*sst(0.026,0.0,np.hypot(x,z-1.630))*(y<-0.16)*0.24
    ears=head*(np.abs(x)>0.082)*0.26
    chin=head*sst(0.03,0.0,np.hypot(x,z-1.562))*(y<-0.13)*0.10
    hands=(z<0.93)*0.14*sst(0.3,0.7,fbm(P,60,2,3)); knuck=(z<0.93)*0.10*sst(0.55,0.75,fbm(P,140,2,4))
    for w in (blush,nose,ears,chin,hands,knuck): c=c*(1-w[:,None])+red*w[:,None]
    front_=head*sst(1.70,1.74,z)*(y<-0.10)*0.10; c=c*(1-front_[:,None])+col(0.78,0.60,0.44)*front_[:,None]     # front un peu plus jaune
    stub=head*(z<1.612)*(y<-0.045)*sst(1.612,1.585,z)*0.10
    c=c*(1-stub[:,None])+col(0.56,0.43,0.38)*stub[:,None]
    taches=sst(0.70,0.80,fbm(P,(300,300,300),2,23))*0.10; c=c*(1-taches[:,None])+col(0.55,0.36,0.30)*taches[:,None]
    # levres
    lz=params['lip_z']; lip=sst(1.0,0.55,np.sqrt((x/0.026)**2+((z-lz)/0.0100)**2))*(y<-0.145)
    c=c*(1-0.55*lip[:,None])+col(0.66,0.36,0.34)*0.55*lip[:,None]
    fente=sst(0.0016,0.0004,np.abs(z-lz+0.0006+0.004*(np.abs(x)/0.026)**2))*(np.abs(x)<0.027)*(y<-0.145)      # commissures tombantes
    c=c*(1-0.6*fente[:,None])+col(0.25,0.12,0.11)*0.6*fente[:,None]
    # yeux: bord des paupieres, cernes legers, pli de paupiere
    ex,ey,ez,er=params['eye']
    for sx in (1,-1):
        d=np.sqrt((x-sx*ex)**2+(y-ey)**2+(z-ez)**2)
        lash=np.where(z>ez+0.001,sst(er*1.42,er*1.10,d)*0.85,sst(er*1.22,er*1.06,d)*0.30)
        c=c*(1-lash[:,None])+col(0.13,0.08,0.07)*lash[:,None]
        lid=sst(er*2.2,er*1.2,d)*sst(ez+er*0.3,ez+er*0.9,z)*(y<-0.10)*0.22
        c=c*(1-lid[:,None])+col(0.50,0.30,0.27)*lid[:,None]
        bag=sst(er*2.6,er*1.3,d)*(z<ez)*(y<-0.10)*0.16
        c=c*(1-bag[:,None])+col(0.60,0.40,0.42)*bag[:,None]
        # sourcils : epais, bas, fronces vers le nez (planche)
        bp=[(sx*0.010,ez+0.0118),(sx*0.026,ez+0.0162),(sx*0.044,ez+0.0180),(sx*0.058,ez+0.0150)]
        d2,t=seg_dist2(x,z,bp); th=0.0088*np.sin(np.clip(t*1.15+0.18,0,1)*np.pi)**0.6*(1-0.35*t)*(0.85+0.3*fbm(P,(260,900,260),2,5))
        brow=sst(th,th*0.2,d2)*(y<-0.105)*(z>ez+0.005)*(0.70+0.30*fbm(P,(1500,500,500),2,7))
        c=c*(1-0.92*brow[:,None])+col(0.105,0.065,0.05)*0.92*brow[:,None]
    # ---- visage consume (cote +X) : croute turquoise sombre craquelee, du front au cou, bord dechiquete ; fissures claires continues
    wob=0.010*(fbm(P,48,3,8)-0.5)*2+0.005*(fbm(P,170,2,9)-0.5)*2
    xb=np.interp(z,[1.47,1.50,1.555,1.593,1.625,1.66,1.70,1.76],[0.035,0.004,0.012,0.029,0.022,0.011,0.008,0.004])
    cz=(z>1.44)&(x>-0.01)
    fm=sst(-0.0015,0.0025,x+wob-xb)*sst(1.445,1.47,z)*cz
    rim=sst(-0.005,-0.0005,x+wob-xb)*sst(1.445,1.47,z)*cz*(1-fm)*0.6
    F1,F2=worley3(P+0.012*(fbm(P,45,2,104)-0.5)[:,None],58.0,seed=41); e=F2-F1; plq=1-(1-sst(0.012,0.045,e))*sst(0.30,0.50,fbm(P,38,2,105))            # petites plaques
    pid=fbm(P,70,2,43)
    tealskin=(col(0.018,0.095,0.125)[None,:]*(1-pid[:,None])+col(0.045,0.255,0.305)[None,:]*pid[:,None])*(0.65+0.7*fbm(P,240,3,6))[:,None]
    crust=tealskin*(0.35+0.65*plq)[:,None]
    def chemin(pts,amp=0.0030):
        jx=amp*(fbm(P,70,2,61)-0.5)*2; jz=amp*(fbm(P,70,2,67)-0.5)*2; d_,t_=seg_dist2(x+jx,z+jz,pts); return d_
    CH=[[(0.046,1.752),(0.040,1.722),(0.050,1.700),(0.059,1.668),(0.054,1.636),(0.044,1.606),(0.050,1.566),(0.040,1.522),(0.046,1.48)],
        [(0.054,1.636),(0.074,1.626),(0.090,1.600)],[(0.022,1.654),(0.031,1.630),(0.037,1.600),(0.030,1.570)],[(0.044,1.606),(0.066,1.590),(0.078,1.560)]]
    dmin=np.full(N,1e9)
    for pts in CH: dmin=np.minimum(dmin,chemin(pts))
    line=sst(0.0011,0.0004,dmin)*fm; halo=sst(0.0048,0.0008,dmin)*fm
    c=c*(1-0.45*rim[:,None])+col(0.36,0.33,0.34)[None,:]*0.45*rim[:,None]
    c=c*(1-fm[:,None])+crust*fm[:,None]
    fin=(1-plq)*fm; c=c*(1-0.55*fin[:,None])+col(0.10,0.62,0.66)*0.55*fin[:,None]
    c=c*(1-0.55*halo[:,None])+col(0.10,0.62,0.66)*0.55*halo[:,None]
    c=c*(1-line[:,None])+col(0.55,1.0,0.95)*line[:,None]
    E=np.outer(line*0.70+halo*0.10+fm*0.010*plq+fin*0.20,TEAL)
    hgt_face=fm*(0.0006*plq-0.0006)-0.0018*line-0.0006*halo-0.0005*rim*sst(-0.003,-0.001,x+wob-xb)
    # ---- bras droit (x<0): reseau de veines turquoise
    arm=(x<-0.185)&(z<1.50)
    S,TH,D=polyline_param(P,params['arm_R'])
    ncell=5; Ltot=params['arm_len']
    am=arm*sst(0.04,0.13,S)*(1-sst(Ltot-0.20,Ltot-0.13,S))
    line,halo=cracks(S/0.062,(TH/(2*math.pi)+0.5)*ncell,P,11,w=0.05,keep=(0.36,0.50),lowf=11,warp=0.5,period=ncell)
    line*=am; halo*=am
    c=c*(1-0.22*halo[:,None])+col(0.30,0.55,0.58)*0.22*halo[:,None]
    c=c*(1-0.85*line[:,None])+col(0.12,0.72,0.70)*0.85*line[:,None]
    E=E+np.outer(line*0.5+halo*0.02,TEAL)
    pores=worley3(P,950.0,seed=17)[0]; rides=fbm(P,(420,420,160),2,19)
    c=c*(0.96+0.08*sst(0.42,0.12,pores))[:,None]
    alb[m]=c; emis[m]=E; rough[m]=0.50+0.16*rides-0.14*lip-0.06*(nose>0.05)+0.22*fm
    hgt[m]=hgt_face-0.0016*np.maximum(line,0)-0.0007*halo-0.00016*sst(0.42,0.12,pores)*(1-fm)+0.00010*(rides-0.5)
    skin_mask=m.copy()
    # ------------------------------------------------ tunique / jupe (cuir en plaques)
    def plaques(name,base,tw,thh,seed,rivet=True):
        m=M(name); P=pos[m]; x,y,z=P[:,0],P[:,1],P[:,2]
        arc=np.arctan2(x,-y)*0.17; row=np.floor(z/thh); u=(arc/tw+0.5*np.mod(row,2)+hash2(row,row*0,seed)*0.3); a=u-np.floor(u); b=z/thh-row; tid=hash2(np.floor(u).astype(np.int64),row.astype(np.int64),seed+1)
        edge=np.minimum(np.minimum(a,1-a)*tw,np.minimum(b,1-b)*thh)
        c=np.tile(base,(len(P),1))*(0.80+0.40*tid)[:,None]
        c*=(0.90+0.2*fbm(P,70,3,seed))[:,None]
        groove=sst(0.0035,0.0008,edge); hi=sst(0.010,0.004,(1-b)*thh)*(1-groove)
        c=c*(1-0.65*groove[:,None]); c=c+hi[:,None]*0.07
        c*= (0.78+0.22*b)[:,None]
        h=0.0025*(1-b)-0.002*groove
        rm=np.zeros(len(P))
        if rivet:
            rv=np.hypot((np.minimum(a,1-a)*tw-0.009),((1-b)*thh-0.009)); rm=sst(0.0042,0.003,rv)
            c=c*(1-rm[:,None])+col(0.62,0.50,0.30)*rm[:,None]; h=h+0.0012*rm
        alb[m]=c; rough[m]=0.62-0.2*rm; metal[m]=0.85*rm; hgt[m]=h
    plaques('tunique',col(0.135,0.115,0.105),0.075,0.058,21)
    plaques('jupe',col(0.125,0.105,0.10),0.052,0.115,31,rivet=False)
    m=M('jupe'); P=pos[m]; alb[m]*= (0.72+0.28*sst(0.70,0.95,P[:,2]))[:,None]
    # ------------------------------------------------ pantalon
    m=M('pantalon'); P=pos[m]
    c=np.tile(col(0.115,0.11,0.115),(len(P),1))*(0.85+0.3*fbm(P,(45,45,9),3,41))[:,None]
    w=fbm(P,(130,130,14),2,43); c*=(0.92+0.16*w)[:,None]
    knee=np.exp(-((P[:,2]-0.50)/0.07)**2)*(P[:,1]<0.0)*0.04; c+=knee[:,None]
    alb[m]=c; rough[m]=0.88; hgt[m]=0.0012*w
    # ------------------------------------------------ cuirs
    m=M('cuir_brun'); P=pos[m]; c=np.tile(col(0.27,0.18,0.115),(len(P),1))*(0.80+0.4*fbm(P,55,3,51))[:,None]
    sc=sst(0.62,0.80,fbm(P,(220,220,40),2,53)); c+=sc[:,None]*0.07
    alb[m]=c; rough[m]=0.55; hgt[m]=0.0006*fbm(P,300,2,55)
    m=M('cuir_noir'); P=pos[m]; c=np.tile(col(0.115,0.10,0.095),(len(P),1))*(0.8+0.4*fbm(P,50,3,61))[:,None]
    alb[m]=c; rough[m]=0.5; hgt[m]=0.0006*fbm(P,300,2,65)
    m=M('botte'); P=pos[m]; c=np.tile(col(0.135,0.11,0.095),(len(P),1))*(0.8+0.4*fbm(P,45,3,71))[:,None]
    scuff=sst(0.55,0.8,fbm(P,90,2,73))*sst(0.16,0.04,P[:,2]); c+=scuff[:,None]*0.10
    cre=np.sin(P[:,2]*260+6*fbm(P,30,2,75))*np.exp(-((P[:,2]-0.13)/0.05)**2); c*=(1+0.08*cre)[:,None]
    alb[m]=c; rough[m]=0.5; hgt[m]=0.0012*cre
    m=M('semelle'); P=pos[m]; c=np.tile(col(0.10,0.095,0.09),(len(P),1))*(0.8+0.4*fbm(P,60,2,81))[:,None]
    tr=np.sin(P[:,1]*330); alb[m]=c; rough[m]=0.9; hgt[m]=0.0015*np.sign(tr)*(np.abs(nobj[m][:,2])<0.5)
    m=M('laiton'); P=pos[m]; c=np.tile(col(0.72,0.53,0.24),(len(P),1))*(0.75+0.5*fbm(P,80,3,91))[:,None]
    alb[m]=c; rough[m]=0.36+0.2*fbm(P,120,2,93); metal[m]=1.0
    # ------------------------------------------------ pierre (epauliere)
    m=M('pierre'); P=pos[m]; c=np.tile(col(0.64,0.62,0.59),(len(P),1))*(0.80+0.30*fbm(P,11,4,101))[:,None]
    eclat=sst(0.72,0.80,fbm(P,(85,85,85),3,131)); c=c*(1-0.55*eclat[:,None])+col(0.22,0.19,0.17)*0.55*eclat[:,None]
    rv=worley3(P,34.0,seed=133)[0]; rivet=sst(0.085,0.06,rv)*sst(0.5,0.6,fbm(P,20,2,135)); c=c*(1-rivet[:,None])+col(0.20,0.19,0.19)*rivet[:,None]
    sp=sst(0.62,0.75,fbm(P,95,2,103)); c*= (1-0.18*sp)[:,None]
    F1,F2=worley3(P+0.05*(fbm(P,14,2,104)-0.5)[:,None],7.5,seed=105); e=F2-F1; line=sst(0.022,0.006,e)*sst(0.40,0.55,fbm(P,9,2,106))
    glow=sst(0.56,0.64,fbm(P,6,2,107))
    c=c*(1-0.75*(line*(1-glow))[:,None])
    gl=sst(0.030,0.008,e)*glow; halo=sst(0.16,0.02,e)*glow
    c=c*(1-0.85*gl[:,None])+col(0.45,1.0,0.92)*0.85*gl[:,None]; c=c*(1-0.25*halo[:,None])+col(0.40,0.72,0.70)*0.25*halo[:,None]
    edge=sst(0.25,0.6,fbm(P,50,3,108))*0.10; c=c*(1-edge[:,None])+col(0.45,0.36,0.30)*edge[:,None]
    alb[m]=c; emis[m]=np.outer(gl*1.0+halo*0.10,TEAL); rough[m]=0.80; hgt[m]=-0.0026*np.maximum(line,gl)+0.0010*fbm(P,60,3,109)
    # ------------------------------------------------ cape
    m=M('cape'); P=pos[m]; x,y,z=P[:,0],P[:,1],P[:,2]
    c=np.tile(col(0.032,0.125,0.150),(len(P),1))*(0.60+0.8*fbm(P,(22,22,6),3,111))[:,None]
    pv=sst(0.62,0.80,fbm(P,7,2,117)); c=c*(1-0.35*pv[:,None])+col(0.16,0.07,0.13)*0.35*pv[:,None]
    c*=(0.75+0.25*sst(0.7,1.4,z))[:,None]
    st=fbm(P,(160,160,6),2,113); c*=(0.90+0.2*st)[:,None]
    gl,halo=cracks(x*7.0+z*2.2+0.7*(y>0),z*2.6,P,115,w=0.020,keep=(0.44,0.50),lowf=5,warp=0.30)
    dk,_=cracks(x*16.0,z*9.0,P,119,w=0.05,keep=(0.40,0.55),lowf=9)
    c=c*(1-0.45*dk[:,None])
    c=c*(1-0.9*gl[:,None])+col(0.50,1.0,0.94)*0.9*gl[:,None]; c=c*(1-0.35*halo[:,None])+col(0.10,0.62,0.62)*0.35*halo[:,None]
    alb[m]=c; emis[m]=np.outer(gl*1.0+halo*0.05,TEAL); rough[m]=0.55; hgt[m]=-0.0022*gl-0.0008*dk+0.0006*st
    # ------------------------------------------------ bandages
    m=M('bandage'); P=pos[m]; c=np.tile(col(0.50,0.46,0.38),(len(P),1))*(0.80+0.35*fbm(P,35,3,121))[:,None]
    ax=np.where((P[:,2]>0.7)[:,None],np.array([0.36,-0.28,-0.89]),np.array([0.09,0.09,-0.99]))
    wr=np.sin((P*ax).sum(1)*2*math.pi/0.016+5*fbm(P,25,2,123)); c*=(0.9+0.1*wr)[:,None]; c*= (1-0.25*sst(0.55,0.8,fbm(P,20,2,125)))[:,None]
    alb[m]=c; rough[m]=0.92; hgt[m]=0.0008*wr
    # ------------------------------------------------ cheveux
    m=M('cheveux'); P=pos[m]; d=np.linalg.norm(P-np.array([0,-0.03,1.70]),axis=1); t=sst(0.10,0.17,d)
    c=(col(0.16,0.10,0.075)[None,:]*(1-t[:,None])+col(0.33,0.215,0.15)[None,:]*t[:,None])*0.38
    s1=fbm(P,(240,240,240),2,131); s2=fbm(P,28,2,133); c*=(0.85+0.3*s1)[:,None]*(0.75+0.5*s2)[:,None]
    alb[m]=c; rough[m]=0.74; hgt[m]=0.0005*s1
    # ------------------------------------------------ yeux (v5 : globe, limbe, iris a fibres, pupille ; oeil consume = iris turquoise lumineux)
    m=M('oeil'); P=pos[m]; x,y,z=P[:,0],P[:,1],P[:,2]; c=np.zeros((len(P),3)); E=np.zeros((len(P),3))
    for sx in (1,-1):
        s_=(x*sx>0); cen=np.array([sx*ex,ey,ez]); fw=np.array(params.get('gaze',(0.0,-1.0,-0.10)))*np.array([sx,1,1]); fw=fw/np.linalg.norm(fw)
        r=P-cen; al=r@fw; dd=np.linalg.norm(r-np.outer(al,fw),axis=1); front=al>0
        ir=er*0.46; pu=er*(0.17 if sx<0 else 0.13)
        iris=sst(ir,ir*0.94,dd)*front; pupil=sst(pu,pu*0.82,dd)*front; limb=sst(ir*0.78,ir*1.0,dd)*iris; u=np.clip(dd/ir,0,1)
        ang=np.arctan2(r@np.array([0,0,1.0]),r@np.array([1.0,0,0])); fib=0.78+0.44*hash2(np.floor((ang+4)*26).astype(np.int64),np.zeros(len(P),dtype=np.int64),7)
        fib=fib*(0.9+0.2*hash2(np.floor((ang+4)*61).astype(np.int64),np.ones(len(P),dtype=np.int64),9))
        veins=sst(0.62,0.80,fbm(P,(500,500,500),2,151))*sst(ir*1.1,ir*2.0,dd)
        if sx<0:
            scl=np.tile(col(0.80,0.76,0.72),(len(P),1)); scl=scl*(1-0.25*veins[:,None])+col(0.70,0.30,0.28)*0.25*veins[:,None]
            ic=col(0.34,0.25,0.17)[None,:]*(1-u[:,None])+col(0.20,0.15,0.11)[None,:]*u[:,None]; ic=ic*fib[:,None]
            ic=ic+np.outer(sst(0.45,0.25,u)*0.10,col(0.9,0.6,0.3))                      # collerette plus claire autour de la pupille
            pc_=col(0.012,0.012,0.014)
        else:
            scl=np.tile(col(0.045,0.20,0.24),(len(P),1))*(0.7+0.6*fbm(P,300,2,153))[:,None]
            ic=col(0.50,1.0,0.94)[None,:]*(1-u[:,None])**1.0+col(0.03,0.42,0.48)[None,:]*u[:,None]; ic=ic*(0.85+0.15*fib)[:,None]
            pc_=col(0.80,1.0,0.98)
        cc=scl*(0.80+0.20*sst(ez+er*0.9,ez-er*0.1,z))[:,None]
        cc=cc*(1-iris[:,None])+ic*iris[:,None]
        cc=cc*(1-0.75*limb[:,None])+col(0.02,0.05,0.06)[None,:]*0.75*limb[:,None]
        cc=cc*(1-pupil[:,None])+pc_[None,:]*pupil[:,None]
        c[s_]=cc[s_]
        if sx>0:
            g_=iris*(0.25+0.75*(1-u)**1.2)*(1-0.7*limb)+pupil*0.3+0.03
            E[s_]=(np.outer(g_,TEAL))[s_]
    alb[m]=c; emis[m]=E; rough[m]=0.12
    # ------------------------------------------------ lumiere peinte
    cov=mid>0
    lightk=(0.60+0.40*ao**0.85)*(0.90+0.10*nobj[...,2])
    alb=np.clip(alb*lightk[...,None],0,1)
    # ------------------------------------------------ normales depuis la hauteur
    gu=(np.roll(hgt,-1,1)-np.roll(hgt,1,1))*0.5; gv=(np.roll(hgt,-1,0)-np.roll(hgt,1,0))*0.5
    du=np.linalg.norm(np.roll(pos,-1,1)-np.roll(pos,1,1),axis=2)*0.5+1e-6; dv=np.linalg.norm(np.roll(pos,-1,0)-np.roll(pos,1,0),axis=2)*0.5+1e-6
    ok=cov&np.roll(cov,-1,1)&np.roll(cov,1,1)&np.roll(cov,-1,0)&np.roll(cov,1,0)&(du<0.01)&(dv<0.01)
    sx_=np.where(ok,-gu/du,0); sy_=np.where(ok,-gv/dv,0); sx_=np.clip(sx_,-1.5,1.5); sy_=np.clip(sy_,-1.5,1.5)
    nt=np.dstack([sx_,sy_,np.ones_like(sx_)])
    base=ntan*2-1; use=skin_mask&(np.abs(np.linalg.norm(base,axis=2)-1)<0.2)
    nt[use,0]+=base[use,0]/np.maximum(base[use,2],0.2); nt[use,1]+=base[use,1]/np.maximum(base[use,2],0.2)
    nt/=np.linalg.norm(nt,axis=2,keepdims=True); nrm=nt*0.5+0.5
    orm=np.dstack([np.clip(0.35+0.65*ao,0,1),np.clip(rough,0.05,1),np.clip(metal,0,1)])
    emis=np.clip(emis,0,1)
    # ------------------------------------------------ marge
    def pad(img,it=16):
        img=img.copy(); filled=cov.copy()
        for _ in range(it):
            acc=np.zeros_like(img); cnt=np.zeros(filled.shape)
            for ax,sh in ((0,1),(0,-1),(1,1),(1,-1)):
                f=np.roll(filled,sh,ax); acc+=np.roll(img,sh,ax)*f[...,None]; cnt+=f
            new=(~filled)&(cnt>0); img[new]=acc[new]/cnt[new][:,None]; filled=filled|new
        return img
    alb=pad(alb); nrm=pad(nrm); orm=pad(orm); emis=pad(emis,4)
    nrm[~cov & (nrm.sum(2)==0)]=(0.5,0.5,1.0)
    return dict(albedo=alb,normal=nrm,orm=orm,emission=emis,cov=cov,hgt=hgt,rough=rough,metal=metal,mid=mid,ao=ao,pos=pos,nobj=nobj,ntan=ntan,skin=skin_mask)

# ================================================================= v3 : couleur lue sur la planche
SPX=423.0; IMW=820; YFEET=781
def bilin(img,px,py):
    h,w=img.shape[:2]; x=np.clip(px,0,w-1.001); y=np.clip(py,0,h-1.001); x0=np.floor(x).astype(int); y0=np.floor(y).astype(int); fx=(x-x0)[:,None]; fy=(y-y0)[:,None]
    return (img[y0,x0]*(1-fx)+img[y0,x0+1]*fx)*(1-fy)+(img[y0+1,x0]*(1-fx)+img[y0+1,x0+1]*fx)*fy
def erode(m):
    return m&np.roll(m,1,0)&np.roll(m,-1,0)&np.roll(m,1,1)&np.roll(m,-1,1)
def boxblur(img,cov,r,passes=2):
    a=np.where(cov,img,0.0).astype(np.float64); c=cov.astype(np.float64)
    for _ in range(passes):
        for ax in (0,1):
            for arr_i in (0,1):
                x=a if arr_i==0 else c; cs=np.cumsum(np.pad(x,[(r+1,r) if k==ax else (0,0) for k in (0,1)],mode='constant'),axis=ax)
                n=x.shape[ax]; hi=np.take(cs,np.arange(2*r+1,2*r+1+n),axis=ax); lo=np.take(cs,np.arange(0,n),axis=ax)
                if arr_i==0: a=hi-lo
                else: c=hi-lo
    return a/np.maximum(c,1e-6)
def pad_img(img,cov,it=16):
    img=img.copy(); filled=cov.copy()
    for _ in range(it):
        acc=np.zeros_like(img); cnt=np.zeros(filled.shape)
        for ax,sh in ((0,1),(0,-1),(1,1),(1,-1)):
            f=np.roll(filled,sh,ax); acc+=np.roll(img,sh,ax)*(f[...,None] if img.ndim==3 else f); cnt+=f
        new=(~filled)&(cnt>0); img[new]=acc[new]/(cnt[new][:,None] if img.ndim==3 else cnt[new]); filled=filled|new
    return img
def normal_from_height(hgt,pos,cov,ntan,skin,hand=None):
    gu=(np.roll(hgt,-1,1)-np.roll(hgt,1,1))*0.5; gv=(np.roll(hgt,-1,0)-np.roll(hgt,1,0))*0.5
    du=np.linalg.norm(np.roll(pos,-1,1)-np.roll(pos,1,1),axis=2)*0.5+1e-6; dv=np.linalg.norm(np.roll(pos,-1,0)-np.roll(pos,1,0),axis=2)*0.5+1e-6
    ok=cov&np.roll(cov,-1,1)&np.roll(cov,1,1)&np.roll(cov,-1,0)&np.roll(cov,1,0)&(du<0.01)&(dv<0.01)
    sx_=np.clip(np.where(ok,-gu/du,0),-2,2); sy_=np.clip(np.where(ok,-gv/dv,0),-2,2)
    if hand is not None: sy_=sy_*hand        # ilots UV en miroir : la bitangente change de sens
    nt=np.dstack([sx_,sy_,np.ones_like(sx_)]); base=ntan*2-1; use=skin&(np.abs(np.linalg.norm(base,axis=2)-1)<0.2)
    nt[use,0]+=base[use,0]/np.maximum(base[use,2],0.2); nt[use,1]+=base[use,1]/np.maximum(base[use,2],0.2)
    nt/=np.linalg.norm(nt,axis=2,keepdims=True); return nt*0.5+0.5
def paint3(params,opt=None):
    opt=opt or {}
    R=paint(params); cov=R['cov']; mid=R['mid']; M=mid[cov]; P0=R['pos'][cov]
    PT=load('bk_post')[...,:3][cov].astype(np.float64); NT=load('bk_nort')[...,:3][cov].astype(np.float64)*2-1
    pl=np.load(W+r"\planche.npy").astype(np.float64); pn=np.load(W+r"\ref\planche_nettoyee.npy").astype(np.float64)/255.0
    Mo=np.load(W+r"\ref\masks.npy"); Mn=np.load(W+r"\ref\masks_nett.npy"); zb=np.load(W+r"\bakes\zbuf.npz")
    ID=lambda n: MATS.index(n)+1
    isover=(M==ID('pierre'))|(M==ID('cape'))
    def samp(img,mask,px,py,ax):
        H,Wd=mask.shape; ok=lambda qx,qy: mask[np.clip(np.rint(qy).astype(int),0,H-1),np.clip(np.rint(qx).astype(int),0,Wd-1)]
        valid=ok(px,py); out=bilin(img,px,py); arm=(np.abs(px-ax)>115)&(py<232)
        for k in (2,4,6,9,12,16,21,27):
            need=~valid
            if not need.any(): break
            qx=np.where(arm,px,px-np.sign(px-ax)*k); qy=np.where(arm,py+np.sign(187-py)*k,py)
            g=ok(qx,qy)&need
            if g.any(): out[g]=bilin(img,qx[g],qy[g]); valid|=g
        return out,valid
    def view(X,back):
        k='b' if back else 'f'; ax=1231 if back else 444; lab=2 if back else 1
        pxw=(-X[:,0] if back else X[:,0])*SPX; py=YFEET-X[:,2]*SPX; dep=(-X[:,1] if back else X[:,1])
        ci=np.clip((pxw+IMW/2).astype(int),0,IMW-1); ri=np.clip(py.astype(int),0,818)
        visF=dep<=zb['full_'+k][ri,ci]+0.02; visB=dep<=zb['body_'+k][ri,ci]+0.02
        cb,vb=samp(pn,erode(Mn==lab),pxw+ax,py,ax); cf,vf=samp(pl,erode(Mo==lab),pxw+ax,py,ax)
        lum=cf.mean(1); teal=(cf[:,1]>cf[:,0]*1.08)&(cf[:,2]>cf[:,0]*1.08)
        okc=np.where(M==ID('cape'),teal,(lum>0.36)|teal)
        col=np.where(isover[:,None],cf,cb); val=np.where(isover,False,vb&visB)       # v4 : pierre et cape entierement peintes
        return col,val
    cF,vF=view(PT,False); cB,vB=view(PT,True)
    wf=np.clip(-NT[:,1]*1.6+0.25,0.02,1)*vF; wb=np.clip(NT[:,1]*1.6+0.25,0.02,1)*vB
    # preferer franchement la vue qui regarde la surface
    wf=wf**2; wb=wb**2; tot=wf+wb; valid=tot>0
    proj=(cF*wf[:,None]+cB*wb[:,None])/np.maximum(tot,1e-9)[:,None]
    # miroir pour les zones du corps cachees des deux cotes
    need=(~valid)&(~isover)
    if need.any():
        Xm=PT.copy(); Xm[:,0]*=-1; c1,v1=view(Xm,False); c2,v2=view(Xm,True)
        w1=np.clip(-NT[:,1]*1.6+0.25,0.02,1)*v1; w2=np.clip(NT[:,1]*1.6+0.25,0.02,1)*v2; t2=w1+w2; g=need&(t2>0)
        proj[g]=((c1*w1[:,None]+c2*w2[:,None])/np.maximum(t2,1e-9)[:,None])[g]; valid|=g
    keep_proc=(M==ID('oeil'))
    valid&=~keep_proc
    proc=R['albedo'][cov]
    # ---- visage : details proceduraux nets, palette de la planche
    sk=(M==ID('peau')); z0=P0[:,2]; headf=sk&(z0>1.585)&(P0[:,1]<-0.02)
    arm_ok=sk&valid&(np.abs(PT[:,0])>0.3)&(proj[:,0]>proj[:,2]*1.15)
    if arm_ok.sum()>500:
        ratio=np.clip(proj[arm_ok].mean(0)/np.maximum(proc[sk&(z0<1.2)].mean(0),1e-3),0.5,1.6)
    else: ratio=np.ones(3)
    ratio=ratio**0.35          # v5 : la planche ne donne qu'une legere teinte
    wface=sst(1.585,1.615,z0)*sst(-0.02,-0.07,P0[:,1])*sk
    A=np.where(valid[:,None],proj,proc*0.9)
    facec=np.clip(proc*ratio[None,:],0,1)
    A=A*(1-wface[:,None])+facec*wface[:,None]
    A=np.where(sk[:,None],facec,A); wface=np.where(sk,1.0,wface)          # v4 : toute la peau est peinte, la planche ne donne que la teinte
    # v4 : flancs — la ou aucune vue ne regarde la surface, matiere peinte a la teinte moyenne de la planche (pas de pixels etires)
    facing=np.clip((np.abs(NT[:,1])-0.22)/0.30,0,1)
    for nm in ('tunique','pantalon','jupe','cuir_brun','cuir_noir','botte','bandage','semelle'):
        mm_=(M==ID(nm))&valid
        if mm_.sum()<50: continue
        good=mm_&(facing>0.9); k_=np.clip(proj[good].mean(0)/np.maximum(proc[mm_].mean(0),1e-3),0.3,2.5) if good.sum()>50 else np.ones(3)
        fb_=np.clip(proc*k_[None,:],0,1); A=np.where(mm_[:,None],A*facing[:,None]+fb_*(1-facing[:,None]),A)
    dark=opt.get('dark',{})
    for nm,k_ in dark.items(): A=np.where((M==ID(nm))[:,None],A*np.array(k_)[None,:],A)
    # ---- emission lue sur la planche (turquoise lumineux)
    lum=A.mean(1); glow=np.clip((np.minimum(A[:,1],A[:,2])-A[:,0]-0.10)*3.2,0,1)*np.clip((lum-0.30)*3.0,0,1)
    glow=np.where(valid&(wface<0.5),glow,0)
    Eproc=R['emission'][cov]*np.where((~valid)|(wface>0.3)|keep_proc|sk,1.0,0.0)[:,None]
    E=np.maximum(Eproc,np.outer(glow,TEAL))
    # ---- relief tire du dessin (traits sombres = creux), grain, usure
    Limg=np.zeros(cov.shape); Limg[cov]=A.mean(1)
    hp=(Limg-boxblur(Limg,cov,7))[cov]; hp2=(Limg-boxblur(Limg,cov,2))[cov]
    isskin=sk; soft=np.where(isskin,0.25,1.0)*np.where(wface>0.3,0.0,1.0)
    h=np.clip(hp*0.012+hp2*0.006,-0.003,0.0025)*soft
    grain=(fbm(P0,260,3,301)-0.5)*0.45; scr=np.clip(fbm(P0,(520,520,60),2,305)-0.62,0,1)*6   # griffures
    leather=np.isin(M,[ID('tunique'),ID('jupe'),ID('cuir_brun'),ID('cuir_noir'),ID('botte'),ID('pantalon')])
    h=h+grain*0.0007*np.where(isskin,0.25,1.0)-scr*0.0006*leather-glow*0.0018
    hgt=np.where(valid,h,R['hgt'][cov]); hgt=np.where(wface>0.3,R['hgt'][cov],hgt)
    N0=R['nobj'][cov]; mrough=np.zeros(len(P0)); stats_micro={}
    if opt.get('micro'):
        wN=np.abs(N0)**4+1e-6; wN/=wN.sum(1,keepdims=True)
        def tri(img,sc):
            h_,w_=img.shape
            def s_(a,b): return img[(np.mod(b*sc,1)*h_).astype(int)%h_,(np.mod(a*sc,1)*w_).astype(int)%w_]
            return wN[:,0]*s_(P0[:,1],P0[:,2])+wN[:,1]*s_(P0[:,0],P0[:,2])+wN[:,2]*s_(P0[:,0],P0[:,1])
        for key,names,sc,amp in opt['micro_map']:
            mm_=np.isin(M,[ID(n_) for n_ in names]); d_=tri(opt['micro'][key]['disp'],sc); r_m=tri(opt['micro'][key]['rough'],sc)
            hgt=np.where(mm_,hgt+amp*(d_-d_[mm_].mean() if mm_.any() else 0),hgt); mrough=np.where(mm_,r_m-(r_m[mm_].mean() if mm_.any() else 0),mrough); stats_micro[key]=int(mm_.sum())
    cav=np.clip(-hp*7,0,1)*soft; edge=np.clip(hp*6,0,1)*soft
    dirt=sst(0.45,0.75,fbm(P0,9,3,311))*np.where(isskin,0.15,0.5)
    A=A*(1-0.30*cav)[:,None]*(1-0.22*dirt*np.where(isover,0.3,1.0))[:,None]*(0.93+0.14*(fbm(P0,150,2,313)))[:,None]
    A=A+(edge*0.10*leather)[:,None]*np.array([1.0,0.92,0.8])+(scr*0.035*leather)[:,None]
    ao=R['ao'][cov]; A=np.clip(A*(0.80+0.20*ao)[:,None],0,1)
    # ---- rugosite / metal d'apres la couleur
    r_,g_,b_=A[:,0],A[:,1],A[:,2]; sat=A.max(1)-A.min(1)
    brass=valid&(r_>g_*1.10)&(g_>b_*1.25)&(lum>0.30)&(sat>0.16)&(~isskin)
    rough=R['rough'][cov].copy(); metal=np.where(valid,0.0,R['metal'][cov])
    rough=np.where(leather&valid,0.74+0.2*cav-0.2*edge+0.1*grain,rough); rough=np.where(M==ID('pierre'),0.85,rough); rough=np.where(M==ID('cape'),0.6,rough)
    rough=np.where(brass,0.36+0.3*scr,rough); metal=np.where(brass,0.9,metal)
    rough=np.clip(rough+0.9*mrough,0.05,1)
    out={}
    def img(v,ch=3):
        a=np.zeros(cov.shape+((ch,) if ch>1 else ())); a[cov]=v; return a
    H=img(hgt,1); Aimg=img(A); Eimg=img(np.clip(E,0,1))
    Pp=R['pos']; dPu=np.roll(Pp,-1,1)-np.roll(Pp,1,1); dPv=np.roll(Pp,-1,0)-np.roll(Pp,1,0)
    hand=np.where((np.cross(dPu,dPv)*R['nobj']).sum(2)<0,-1.0,1.0); out_hand=float((hand[cov]<0).mean())
    nrm=normal_from_height(pad_img(H,cov,8),R['pos'],cov,R['ntan'],np.zeros_like(R['skin']),hand)      # v4 : detail seul ; le haut-poly est ajoute apres cuisson
    orm=np.dstack([img(np.clip((0.35+0.65*ao)*(1-0.4*cav),0,1),1),img(np.clip(rough,0.05,1),1),img(np.clip(metal,0,1),1)])
    out=dict(albedo=pad_img(Aimg,cov),normal=pad_img(nrm,cov),orm=pad_img(orm,cov),emission=pad_img(Eimg,cov,4),cov=cov,hgt=H)
    out['mid']=mid; out['skin']=R['skin']; out['micro']=stats_micro; out['miroir']=out_hand
    out['stats']=dict(valide=float(valid.mean()),peau=float((valid&sk).sum()/max(1,sk.sum())),laiton=int(brass.sum()))
    np.save(W+r"\bakes\hgt.npy",pad_img(H,cov,24).astype(np.float32))     # v4 : marge, sinon pli a chaque couture UV
    return out
