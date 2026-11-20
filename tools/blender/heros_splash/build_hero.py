"""Construit un héros Best Slayer à partir de sa planche face/dos (design/art/concepts).
Chaque silhouette est détourée puis gonflée en volume ; l'avant est texturé par la vue de face,
l'arrière par la vue de dos. Sortie : mesh.npz, textures, joints.json (lus ensuite dans Blender)."""
import numpy as np, json, sys, os
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
BONES=["Hips","Spine","Spine1","Spine2","Neck","Head","HeadTop_End"]+[s+n for s in ("Left","Right") for n in
 ("Shoulder","Arm","ForeArm","Hand","HandIndex1","UpLeg","Leg","Foot","ToeBase")]
def segment(a, band_px=30, dth=0.05, sth=0.012):
    H,W,_=a.shape; yy,xx=np.mgrid[0:H,0:W]; u=xx/W-0.5; v=yy/H-0.5
    band=(xx<band_px)|(xx>W-band_px)|(yy<band_px//2)
    A=np.stack([np.ones_like(u),u,v,u*u,v*v,u*v],-1); fit=np.zeros_like(a)
    for c in range(3):
        coef,*_=np.linalg.lstsq(A[band],a[...,c][band],rcond=None); fit[...,c]=A@coef
    diff=np.abs(a-fit).max(2); g=a.mean(2)
    mean=ndi.uniform_filter(g,7); std=np.sqrt(np.maximum(ndi.uniform_filter(g*g,7)-mean*mean,0))
    fg=(diff>dth)|(std>sth)
    fg=ndi.binary_closing(fg,structure=np.ones((3,3)),iterations=3); fg=ndi.binary_fill_holes(fg)
    fg=ndi.binary_opening(fg,structure=np.ones((3,3)),iterations=2)
    # vides enfermés (entre les jambes, sous un bras) : lisses et de la couleur du fond
    hole=ndi.binary_opening(fg&(std<0.006)&(diff<0.035),structure=np.ones((3,3)),iterations=2)
    lab,n=ndi.label(hole)
    for i,sz in enumerate(ndi.sum(hole,lab,range(1,n+1))):
        if sz>150: fg[ndi.binary_dilation(lab==i+1,iterations=3)]=False
    return fg
def fill_bg(a, fg):
    idx=ndi.distance_transform_edt(~fg,return_distances=False,return_indices=True); return a[idx[0],idx[1]]
def glow_map(alb):
    r,g,b=alb[...,0],alb[...,1],alb[...,2]
    return alb*ndi.gaussian_filter(((g>0.5)&(b>0.5)&(r<0.62*g)).astype(np.float32),0.8)[...,None]
def save(arr,path): Image.fromarray((np.clip(arr,0,1)*255).astype(np.uint8)).save(path)
def poly_mask(poly,W,H):
    m=Image.new("L",(W,H),0); ImageDraw.Draw(m).polygon(poly,fill=255); return np.asarray(m)>0
def chain_w(pts,J,names,end,bw=0.15):
    hs=[np.array(J[n],float) for n in names]+[np.array(J[end],float)]
    best=np.full(len(pts),1e9); bi=np.zeros(len(pts),int); bt=np.zeros(len(pts))
    for i in range(len(names)):
        d=hs[i+1]-hs[i]; t=np.clip(((pts-hs[i])@d)/(d@d),0,1); dist=np.linalg.norm(pts-(hs[i]+t[:,None]*d),axis=1)
        m=dist<best; best[m]=dist[m]; bi[m]=i; bt[m]=t[m]
    Wt=np.zeros((len(pts),len(BONES)),np.float32); col=[BONES.index(n) for n in names]
    for k in range(len(pts)):
        i=bi[k]; t=bt[k]; w=1.0
        if t<bw and i>0: w=0.5+0.5*t/bw; Wt[k,col[i-1]]=1-w
        elif t>1-bw and i<len(names)-1: w=0.5+0.5*(1-t)/bw; Wt[k,col[i+1]]=1-w
        Wt[k,col[i]]=w
    return Wt
def relief(m, mode, S, k=1.0, hmax=0.1, thick=0.03, rad=41):
    dist=ndi.distance_transform_edt(m)
    if mode=="round":
        R=ndi.maximum_filter(dist,size=rad); return np.minimum(k*np.sqrt(np.clip(R*R-(R-dist)**2,0,None)),hmax/S)
    return np.minimum(dist*1.2,thick/2/S)
def grid_mesh(m,h,step,place,uv_front,uv_back):
    H,W=m.shape; ys=np.arange(0,H,step); xs=np.arange(0,W,step); ins=m[np.ix_(ys,xs)]; hh=h[np.ix_(ys,xs)]
    pad=np.pad(ins,1); bnd=np.zeros_like(ins)
    for dy in (-1,0,1):
        for dx in (-1,0,1): bnd|=~pad[1+dy:1+dy+ins.shape[0],1+dx:1+dx+ins.shape[1]]
    bnd&=ins; fi=-np.ones(ins.shape,int); bk=-np.ones(ins.shape,int); V=[];UV=[];P=[]
    for j,i in zip(*np.where(ins)):
        px,py=xs[i],ys[j]; fi[j,i]=len(V); V.append(place(px,py,0.0 if bnd[j,i] else hh[j,i],+1)); UV.append(uv_front(px,py)); P.append((px,py))
    for j,i in zip(*np.where(ins&~bnd)):
        px,py=xs[i],ys[j]; bk[j,i]=len(V); V.append(place(px,py,hh[j,i],-1)); UV.append(uv_back(px,py)); P.append((px,py))
    bk=np.where(bnd,fi,bk); F=[]
    for j in range(ins.shape[0]-1):
        for i in range(ins.shape[1]-1):
            q=[(j,i),(j,i+1),(j+1,i+1),(j+1,i)]; qq=[c for c in q if ins[c]]
            if len(qq)<3: continue
            f=[fi[c] for c in reversed(qq)]; b=[bk[c] for c in qq]
            F.append(f+[-1]*(4-len(f)))
            if set(b)-set(f): F.append(b+[-1]*(4-len(b)))
    return np.array(V,np.float32),np.array(UV,np.float32),np.array(F,np.int32),np.array(P,float)
def build(cfg, out):
    os.makedirs(out,exist_ok=True)
    a=np.asarray(Image.open(cfg["image"]).convert("RGB")).astype(np.float32)/255; H,W,_=a.shape
    fg=segment(a); ax,bx=cfg["front_axis"],cfg["back_axis"]; top,feet=cfg["head_top"],cfg["feet"]; S=cfg["height"]/(feet-top)
    # recalage de la vue de dos sur le miroir de la vue de face
    x0=int(ax-cfg["half_width"]); x1=int(ax+cfg["half_width"]); fm=fg[:,x0:x1][:,::-1]; best=(-1,0,0)
    for dx in range(-14,15,2):
        for dy in range(-8,9,2):
            bxs=int(bx-cfg["half_width"])+dx
            if bxs<0 or bxs+fm.shape[1]>W: continue
            sc=(fm&np.roll(fg[:,bxs:bxs+fm.shape[1]],-dy,0)).sum()
            if sc>best[0]: best=(sc,dx,dy)
    _,dx,dy=best; print("recalage dos dx,dy",dx,dy,"recouvrement",round(best[0]/fm.sum(),3))
    core=ndi.binary_erosion(fg,iterations=2)   # on écarte le liseré de fond autour du dessin
    J=cfg["joints"]; V=[];UV=[];F=[];Wt=[];off=0
    for p in cfg["parts"]:
        m=poly_mask(p["poly"],W,H)&core; m=ndi.gaussian_filter(m.astype(np.float32),1.0)>0.5
        h=relief(m,p.get("mode","round"),S,p.get("k",1.0),p.get("hmax",0.1),p.get("thick",0.03))
        z0=p.get("z0",0.0); fy=p.get("foot_y")
        def place(px,py,hv,side):
            z=z0+side*hv*S
            if fy and py>fy: z+=0.07*min(1.0,(py-fy)/45.0)
            return ((px-ax)*S,(feet-py)*S,z)
        v,uv,f,P=grid_mesh(m,h,p.get("step",3),place,lambda px,py:(px/W,1-py/H),lambda px,py:((bx+dx+ax-px)/W,1-(py+dy)/H))
        if "rigid" in p:
            w=np.zeros((len(v),len(BONES)),np.float32); w[:,BONES.index(p["rigid"])]=1
        else: w=chain_w(P,J,p["bones"],p["end"])
        V.append(v);UV.append(uv);Wt.append(w);F.append(np.where(f>=0,f+off,-1)); off+=len(v); print(p["name"],len(v),"sommets")
    V=np.concatenate(V);F=np.concatenate(F)
    np.savez_compressed(out+"/mesh.npz",V=V,UV=np.concatenate(UV),F=F,W=np.concatenate(Wt),bones=np.array(BONES))
    alb=fill_bg(a,ndi.binary_erosion(fg,iterations=4)); save(alb,out+"/albedo.png"); save(glow_map(alb),out+"/emission.png")
    J3={k:[(p[0]-ax)*S,(feet-p[1])*S,0.0] for k,p in J.items()}
    for k in ("LeftToeBase","RightToeBase"): J3[k][2]=0.11
    json.dump({"J":J3},open(out+"/joints.json","w"))
    print("total sommets",len(V),"triangles",int((F[:,3]>=0).sum())*2+int((F[:,3]<0).sum()))
def build_weapon(cfg,out):
    a=np.asarray(Image.open(cfg["image"]).convert("RGB")).astype(np.float32)/255; H,W,_=a.shape
    fg=segment(a,band_px=45); m=poly_mask(cfg["poly"],W,H)&ndi.binary_erosion(fg,iterations=2); m=ndi.gaussian_filter(m.astype(np.float32),1.2)>0.5
    G=np.array(cfg["guard"],float); T=np.array(cfg["tip"],float); d=(T-G)/np.linalg.norm(T-G); n=np.array([d[1],-d[0]]); S=cfg["scale"]
    h=relief(m,"flat",S,thick=cfg["thick"]); x0,y0,x1,y1=cfg["crop"]
    def place(px,py,hv,side):
        w=np.array([px,py],float)-G; return (float(w@n)*S,side*hv*S,cfg["guard_z"]+float(w@d)*S)
    uvf=lambda px,py:((px-x0)/(x1-x0),1-(py-y0)/(y1-y0))
    v,uv,f,_=grid_mesh(m,h,cfg.get("step",4),place,uvf,uvf)
    np.savez_compressed(out+"/arme.npz",V=v,UV=uv,F=f)
    alb=fill_bg(a,ndi.binary_erosion(m,iterations=3))[y0:y1,x0:x1]; save(alb,out+"/arme_albedo.png"); save(glow_map(alb),out+"/arme_emission.png")
    print("arme",len(v),"sommets | longueur",round(float(v[:,2].max()-v[:,2].min()),2),"largeur",round(float(v[:,0].max()-v[:,0].min()),2))
if __name__=="__main__":
    cfg=json.load(open(sys.argv[1])); out=sys.argv[2]; build(cfg,out)
    if "weapon" in cfg: build_weapon(cfg["weapon"],out)
