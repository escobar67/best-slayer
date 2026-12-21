# Aperçu SANS Unreal du HUD de combat et des cartes : reproduit avec PIL les mesures, polices et couleurs de
# Source/BestSlayer/Private/UI/*.cpp (NativePaint). Ce n'est PAS une capture du moteur (pas de rendu Slate réel).
# Usage : python3 unreal/tools/hud_emulation.py <fond 16:9> <dossier de sortie>
# Émulation PIL du dessin NativePaint (mêmes mesures 1080p, mêmes polices, mêmes couleurs) : PAS une capture Unreal.
import sys, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter
FONTS='/home/user/best-slayer/assets/ui/fonts/'
def F(name,px): return ImageFont.truetype(FONTS+name, int(px))
U='/home/user/best-slayer/unreal/BestSlayer/Fonts/'
def corm(px): return ImageFont.truetype(U+'Cormorant-SemiBold.ttf',int(px))
def sans(px): return ImageFont.truetype(U+'SourceSans3-Body.ttf',int(px))
def semi(px): return ImageFont.truetype(U+'SourceSans3-SemiBold.ttf',int(px))
def bold(px): return ImageFont.truetype(U+'SourceSans3-Bold.ttf',int(px))
INK=(8,12,18); IVORY=(236,230,218); DIM=(141,153,166); STEEL=(158,198,206); COPPER=(200,145,90); GOLD=(255,201,60)
HIGH=(76,184,138); MID=(232,223,198); LOW=(224,51,31); TRAIL=(244,230,200)
W,H=1920,1080
def base(bg):
    im=Image.open(bg).convert('RGB').resize((W,H)); return im.convert('RGBA')
def over(im,draw_fn):
    layer=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(layer); draw_fn(d,layer); return Image.alpha_composite(im,layer)
def rect(d,x,y,w,h,c,a): d.rectangle([x,y,x+w-1,y+h-1],fill=c+(int(255*a),))
def frame(d,x,y,w,h,t,c,a): d.rectangle([x,y,x+w-1,y+h-1],outline=c+(int(255*a),),width=max(1,int(t)))
def grad(layer,x,y,w,h,along_x,stops):
    g=Image.new('RGBA',(int(w),int(h)))
    px=g.load()
    n=int(w if along_x else h)
    for i in range(n):
        t=i/max(n-1,1)
        for k in range(len(stops)-1):
            if stops[k][0]<=t<=stops[k+1][0]:
                u=(t-stops[k][0])/max(stops[k+1][0]-stops[k][0],1e-6); a=stops[k][1]; b=stops[k+1][1]
                c=tuple(int(a[j]+(b[j]-a[j])*u) for j in range(4)); break
        if along_x:
            for j in range(int(h)): px[i,j]=c
        else:
            for j in range(int(w)): px[j,i]=c
    layer.alpha_composite(g,(int(x),int(y)))
def text(d,x,y,s,f,c,a=1,sh=2):
    if sh: d.text((x,y+sh),s,font=f,fill=(0,0,0,int(140*a))); d.text((x+sh,y+sh*1.5),s,font=f,fill=(0,0,0,int(64*a)))
    d.text((x,y),s,font=f,fill=c+(int(255*a),))
def tsize(d,s,f):
    b=d.textbbox((0,0),s,font=f); return b[2]-b[0], b[3]
def ctext(d,cx,y,s,f,c,a=1,sh=2):
    w,h=tsize(d,s,f); text(d,cx-w/2,y,s,f,c,a,sh); return w,h
def rule(layer,cx,y,w,c,a):
    grad(layer,cx-w/2,y,w,1,True,[(0,c+(0,)),(0.3,c+(int(255*a),)),(0.7,c+(int(255*a),)),(1,c+(0,))])
def wrap(d,s,f,width):
    out=[];line=''
    for w in s.split():
        t=w if not line else line+' '+w
        if line and tsize(d,t,f)[0]>width: out.append(line); line=w
        else: line=t
    if line: out.append(line)
    return out

def hud(im,cur,mx,trail,wave_title,banner=None,low=0.0,sub=None):
    def fn(d,layer):
        S=1.0
        if low>0:
            dep=int(1080*0.16); e=LOW+(int(255*low),); m=LOW+(int(255*low*0.35),); z=LOW+(0,)
            grad(layer,0,0,W,dep,False,[(0,e),(0.35,m),(1,z)]); grad(layer,0,H-dep,W,dep,False,[(0,z),(0.65,m),(1,e)])
            grad(layer,0,0,dep,H,True,[(0,e),(0.35,m),(1,z)]); grad(layer,W-dep,0,dep,H,True,[(0,z),(0.65,m),(1,e)])
        left=58; top=H-120; width=576; bt=top+36; bh=16
        big=bold(28); small=bold(20)
        cw,ch=tsize(d,str(cur),big); text(d,left,top,str(cur),big,IVORY)
        text(d,left+cw+6,top+8,'/ %d'%mx,small,DIM)
        rect(d,left-3,bt-3,width+6,bh+6,INK,0.86); frame(d,left-3,bt-3,width+6,bh+6,1,STEEL,0.42); rect(d,left-7,bt-3,2,bh+6,COPPER,0.9)
        r=cur/mx; fill=int(width*r)
        band=HIGH if r>0.6 else (MID if r>0.3 else LOW)
        if trail>r: rect(d,left+fill,bt,int(width*trail)-fill,bh,TRAIL,0.9)
        k=lambda c,s:tuple(min(int(v*s),255) for v in c)
        grad(layer,left,bt,fill,bh,False,[(0,k(band,1.22)+(255,)),(0.45,band+(255,)),(1,k(band,0.62)+(255,))])
        d2=ImageDraw.Draw(layer); rect(d2,left,bt,fill,1,(255,255,255),0.28); rect(d2,left+fill-2,bt,2,bh,k(band,1.5),0.9)
        for q in (1,2,3): rect(d2,left+int(width*q/4),bt,1,bh,INK,0.55)
        # vague
        col=COPPER if 'Boss' in wave_title else IVORY
        tw,th=ctext(d2,W/2,22,wave_title,corm(34),col)
        rule(layer,W/2,22+th+6,tw+60,STEEL,0.5)
        if sub: ctext(ImageDraw.Draw(layer),W/2,22+th+12,sub,sans(20),DIM)
        if banner:
            t,s,c,lc=banner; d3=ImageDraw.Draw(layer)
            tf=corm(40); sf=sans(19); tw,th=tsize(d3,t,tf); sh=(tsize(d3,s,sf)[1]+4) if s else 0
            pad=18; bh2=th+sh+2*pad; bw=max(tw+420,760); top2=106
            grad(layer,W/2-bw/2,top2,bw,bh2,True,[(0,INK+(0,)),(0.25,INK+(184,)),(0.75,INK+(184,)),(1,INK+(0,))])
            rule(layer,W/2,top2,bw*0.8,lc,0.75); rule(layer,W/2,top2+bh2,bw*0.8,lc,0.75)
            d3=ImageDraw.Draw(layer); ctext(d3,W/2,top2+pad,t,tf,c,1,3)
            if s: ctext(d3,W/2,top2+pad+th+4,s,sf,IVORY,0.9)
    return over(im,fn)

RAR={'commun':((154,160,166),(110,116,123),'COMMUN',0),'rare':((61,123,255),(110,116,123),'RARE',1),'super_rare':((163,91,255),(169,155,196),'SUPER RARE',2),
     'epique':((255,63,164),(169,155,196),'ÉPIQUE',3),'legendaire':((255,201,60),(184,151,90),'LÉGENDAIRE',4)}
def cards(im,title,items,sel,locked=False):
    def fn(d,layer):
        rect(d,0,0,W,H,INK,0.58)
        grad(layer,0,0,W,H,False,[(0,INK+(140,)),(0.35,INK+(0,)),(0.7,INK+(0,)),(1,INK+(153,))])
        d=ImageDraw.Draw(layer)
        tw,th=ctext(d,W/2,64,title,corm(64),IVORY,1,3); rule(layer,W/2,64+th+10,tw+240,STEEL,0.6)
        n=len(items); cw,chh,gap=330,450,40; row=n*cw+(n-1)*gap
        for i,(name,rar,eff,tags) in enumerate(items):
            rc,fc,lab,rank=RAR[rar]; x=W/2-row/2+i*(cw+gap); y=190-(14 if i==sel else 0)
            dim=0.82 if locked else 1
            d=ImageDraw.Draw(layer)
            if i==sel:
                a=int(255*0.30); sp=22
                grad(layer,x,y-sp,cw,sp,False,[(0,rc+(0,)),(1,rc+(a,))]); grad(layer,x,y+chh,cw,sp,False,[(0,rc+(a,)),(1,rc+(0,))])
                grad(layer,x-sp,y,sp,chh,True,[(0,rc+(0,)),(1,rc+(a,))]); grad(layer,x+cw,y,sp,chh,True,[(0,rc+(a,)),(1,rc+(0,))])
                d=ImageDraw.Draw(layer)
            rect(d,x,y,cw,chh,INK,0.94)
            grad(layer,x,y,cw,chh,False,[(0,rc+(int(51*dim),)),(0.42,rc+(0,)),(1,(0,0,0,89))])
            d=ImageDraw.Draw(layer)
            fcol=tuple(int(fc[j]+(255-fc[j])*(0.35 if i==sel else 0)) for j in range(3))
            frame(d,x,y,cw,chh,2,fcol,(1 if i==sel else 0.75)*dim); frame(d,x+6,y+6,cw-12,chh-12,1,fc,0.28)
            cc=tuple(int(fc[j]+(255-fc[j])*0.25) for j in range(3))
            for kx in (0,1):
                for ky in (0,1):
                    X=x+cw-18 if kx else x; Y=y+chh-4 if ky else y; rect(d,X,Y,18,4,cc,dim)
                    X2=x+cw-4 if kx else x; Y2=y+chh-18 if ky else y; rect(d,X2,Y2,4,18,cc,dim)
            grad(layer,x+8,y+8,cw-16,128,False,[(0,rc+(0,)),(0.5,rc+(int(41*dim),)),(1,rc+(0,))]); d=ImageDraw.Draw(layer)
            ex,ey=x+cw/2,y+74-(4 if i==sel else 0); er=38+(3 if i==sel else 0)
            def dia(r,width,col,a,fill=False):
                pts=[(ex,ey-r),(ex+r,ey),(ex,ey+r),(ex-r,ey)]
                if fill: d.polygon(pts,fill=col+(int(255*a),))
                else: d.line(pts+[pts[0]],fill=col+(int(255*a),),width=width)
            dia(er,2,fc,0.9*dim); dia(er*0.62,1,rc,0.8*dim); dia(er*0.26,0,tuple(int(rc[j]+(255-rc[j])*0.3) for j in range(3)),dim,True)
            d.line([(ex-er*1.9,ey),(ex-er*1.15,ey)],fill=fc+(153,),width=1); d.line([(ex+er*1.15,ey),(ex+er*1.9,ey)],fill=fc+(153,),width=1)
            sf=semi(18); key='[%d]'%(i+1); kw,kh=tsize(d,key,sf); lw,_=tsize(d,lab,sf); pw=6*8+5*4
            lx=x+cw/2-(kw+12+pw+12+lw)/2; ly=y+124
            text(d,lx,ly,key,sf,rc,dim,1); lx+=kw+12
            for k in range(6):
                px=lx+k*12; py=ly+(kh-8)/2+2
                if k<=rank: rect(d,px,py,8,8,rc,dim)
                else: frame(d,px,py,8,8,1,rc,0.5*dim)
            lx+=pw+12; text(d,lx,ly,lab,sf,rc,dim,1)
            yy=ly+kh+16
            for ln in wrap(d,name,corm(32),cw-48)[:2]:
                ctext(d,x+cw/2,yy,ln,corm(32),IVORY,1,1); yy+=32*1.05
            if tags:
                yy+=6; _,h2=ctext(d,x+cw/2,yy,'  ·  '.join(tags),sf,STEEL,0.9*dim,1); yy+=h2
            yy+=10; rule(layer,x+cw/2,yy,cw*0.6,fc,0.5); d=ImageDraw.Draw(layer); yy+=14
            bottom=y+chh-54; fs=20
            if len(wrap(d,eff,sans(20),cw-52))*20*1.3+4>bottom-yy: fs=18
            lh=fs*1.3
            for ln in wrap(d,eff,sans(fs),cw-52)[:max(int((bottom-yy)//lh),0)]:
                ctext(d,x+cw/2,yy,ln,sans(fs),IVORY,0.92,1); yy+=lh
            ctext(d,x+cw/2,y+chh-44,'Nouveau',sf,STEEL,1,1)
        hint='Arrête de cliquer pour choisir…' if locked else 'Clic, touches 1 / 2 / 3 ou manette (gauche/droite + A) pour choisir'
        ctext(d,W/2,190+450+46,hint,semi(19),STEEL if locked else DIM,1,1)
    return over(im,fn)

bg=sys.argv[1]; outdir=sys.argv[2]
im=base(bg)
hud(im,54,100,0.70,'Vague 3 / 3',('VAGUE 3','Dernière vague avant le boss !',IVORY,STEEL)).convert('RGB').save(outdir+'/emu-hud-vague.png')
hud(im,22,100,0.22,'Boss final',('LE CONTREMAÎTRE','Boss final',COPPER,COPPER),low=0.55).convert('RGB').save(outdir+'/emu-hud-boss-vie-basse.png')
hud(im,100,100,1.0,'Prépare-toi…',None,sub='0:04').convert('RGB').save(outdir+'/emu-hud-preparation.png')
items=[('Lame de renfort','epique','Lance une lame boomerang de plus en éventail. Jusqu’à 4 exemplaires.',['ATTAQUE']),
       ('Cape du Dernier Souffle','legendaire','Un coup mortel te laisse à 1 PV et repousse tout ; 4 s où tes coups te soignent. Se recharge en 30 éliminations.',[]),
       ('Œil du Chasseur','super_rare','+20 % de chance de critique, critiques +50 % plus forts.',['CRITIQUE'])]
cards(hud(im,54,100,0.54,'Vague 2 / 3'),'NIVEAU 2 !',items,1).convert('RGB').save(outdir+'/emu-cartes.png')
