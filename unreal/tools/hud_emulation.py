# Aperçu SANS Unreal du HUD de combat et des cartes : reproduit avec PIL les mesures, polices et couleurs de
# Source/BestSlayer/Private/UI/*.cpp (NativePaint). Ce n'est PAS une capture du moteur (pas de rendu Slate réel).
# Usage : python3 unreal/tools/hud_emulation.py <fond 16:9> <dossier de sortie>
# Émulation PIL du dessin NativePaint (mêmes mesures 1080p, mêmes polices, mêmes couleurs) : PAS une capture Unreal.
import sys, math
from PIL import Image, ImageDraw, ImageFont, ImageFilter
import os
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..'))+'/'
FONTS=ROOT+'assets/ui/fonts/'
def F(name,px): return ImageFont.truetype(FONTS+name, int(px))
U=ROOT+'unreal/BestSlayer/Fonts/'
def corm(px): return ImageFont.truetype(U+'Cormorant-SemiBold.ttf',int(px))
def sans(px): return ImageFont.truetype(U+'SourceSans3-Body.ttf',int(px))
def semi(px): return ImageFont.truetype(U+'SourceSans3-SemiBold.ttf',int(px))
def bold(px): return ImageFont.truetype(U+'SourceSans3-Bold.ttf',int(px))
INK=(8,12,18); IVORY=(236,230,218); DIM=(141,153,166); STEEL=(158,198,206); COPPER=(200,145,90); GOLD=(255,201,60)
HIGH=(76,184,138); MID=(232,223,198); LOW=(224,51,31); TRAIL=(143,134,118)
BFILL=(196,32,26); BTOP=(255,90,60); BTRAIL=(244,230,200); BBACK=(18,12,14); BFRAME=(185,168,138); BNAME=(255,217,153)
W,H=1920,1080
def base(bg):
    im=Image.open(bg).convert('RGB').resize((W,H)); return im.convert('RGBA')
def over(im,draw_fn):
    layer=Image.new('RGBA',im.size,(0,0,0,0)); d=ImageDraw.Draw(layer); draw_fn(d,layer); return Image.alpha_composite(im,layer)
def rect(d,x,y,w,h,c,a):
    # Mélange alpha comme Slate (ImageDraw remplacerait les pixels)
    w=int(round(w)); h=int(round(h))
    if w<=0 or h<=0: return
    d._image.alpha_composite(Image.new('RGBA',(w,h),c+(int(255*a),)),(int(round(x)),int(round(y))))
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
def text(d,x,y,s,f,c,a=1,sh=2,stroke=0):
    if stroke:
        d.text((x,y),s,font=f,fill=c+(int(255*a),),stroke_width=stroke,stroke_fill=(0,0,0,int(217*a))); return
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


def k(c,s): return tuple(min(int(v*s),255) for v in c)
def diamond(d,cx,cy,r,col,a,width=0):
    pts=[(cx,cy-r),(cx+r,cy),(cx,cy+r),(cx-r,cy)]
    if width<=0: d.polygon(pts,fill=col+(int(255*a),))
    else: d.line(pts+[pts[0]],fill=col+(int(255*a),),width=width)

def edges(layer,pulse,veil=0.0):
    e=max(pulse*0.6,veil*0.5)
    if e<=0: return
    dep=int(1080*(0.06 if veil>pulse else 0.08))
    hard=LOW+(int(255*e),); soft=LOW+(int(255*e*0.3),); z=LOW+(0,)
    if pulse>0: grad(layer,0,H-dep*2,W,dep*2,False,[(0,INK+(0,)),(1,INK+(int(255*pulse*0.35),))])
    grad(layer,0,0,W,int(dep*0.6),False,[(0,hard),(0.3,soft),(1,z)]); grad(layer,0,H-dep,W,dep,False,[(0,z),(0.7,soft),(1,hard)])
    grad(layer,0,0,dep,H,True,[(0,hard),(0.3,soft),(1,z)]); grad(layer,W-dep,0,dep,H,True,[(0,z),(0.7,soft),(1,hard)])

def hurt_arc(layer,angle,life):
    d=ImageDraw.Draw(layer); cx,cy=W/2,H/2; R=H*0.3; a=life*life; half=math.radians(26)
    for pas,th,al in ((0,14,0.22),(1,4,0.85)):
        for i in range(18):
            t0=i/18; t1=(i+1)/18; a0=angle-half+2*half*t0; a1=angle-half+2*half*t1; mid=1-abs((t0+t1)-1)
            d.line([(cx+math.sin(a0)*R,cy-math.cos(a0)*R),(cx+math.sin(a1)*R,cy-math.cos(a1)*R)],fill=LOW+(int(255*al*a*mid),),width=th)

def vitals(layer,cur,mx,trail,hitflash=0.0):
    d=ImageDraw.Draw(layer)
    left=58; top=H-120; width=576; bt=top+42; bh=20
    big=bold(32); small=bold(22)
    col=tuple(int(IVORY[j]+(LOW[j]-IVORY[j])*hitflash*0.7) for j in range(3))
    cw,ch=tsize(d,str(cur),big); text(d,left,top,str(cur),big,col)
    text(d,left+cw+6,top+8,'/ %d'%mx,small,DIM)
    rect(d,left-3,bt-3,width+6,bh+6,INK,0.86)
    fcol=tuple(int(STEEL[j]+(LOW[j]-STEEL[j])*hitflash) for j in range(3))
    frame(d,left-3,bt-3,width+6,bh+6,1,fcol,0.42+0.5*hitflash); rect(d,left-7,bt-3,2,bh+6,COPPER,0.9)
    r=cur/mx; fill=int(width*r)
    band=HIGH if r>0.6 else (MID if r>0.3 else LOW)
    if trail>r: rect(d,left+fill,bt,int(width*trail)-fill,bh,TRAIL,0.9)
    grad(layer,left,bt,fill,bh,False,[(0,k(band,1.22)+(255,)),(0.45,band+(255,)),(1,k(band,0.62)+(255,))])
    d=ImageDraw.Draw(layer); rect(d,left,bt,fill,1,(255,255,255),0.28)
    if hitflash>0: rect(d,left,bt,fill,bh,INK,0.5*hitflash*hitflash)
    rect(d,left+fill-2,bt,2,bh,k(band,1.5),0.9)
    for q in (1,2,3): rect(d,left+int(width*q/4),bt,1,bh,INK,0.55)
    if trail>r: rect(d,left+fill,bt,2,bh,(0,0,0),0.8)

ICONS=ROOT+'assets/ui/v3/'
def dash(layer,cooldown,secs=0,pad=False):
    d=ImageDraw.Draw(layer); px=82; x=W-70-px; y=H-24-px-22
    layer.alpha_composite(Image.open(ICONS+'slot.png').convert('RGBA').resize((px,px)),(int(x),int(y)))
    ic=Image.open(ICONS+'icon_dash.png').convert('RGBA').resize((int(px*0.68),int(px*0.68)))
    if cooldown>0:
        ic=Image.eval(ic,lambda v:v)  # teinte grise approximée plus bas par le voile
    layer.alpha_composite(ic,(int(x+px*0.16),int(y+px*0.16)))
    d=ImageDraw.Draw(layer)
    if cooldown>0:
        vh=int(px*cooldown); rect(d,x,y,px,vh,(0,0,0),0.55); rect(d,x,y+vh-1,px,2,STEEL,0.85)
    fr=Image.open(ICONS+'bezel.png').convert('RGBA').resize((int(px*1.12),int(px*1.12)))
    layer.alpha_composite(fr,(int(x-px*0.06),int(y-px*0.06)))
    d=ImageDraw.Draw(layer)
    if cooldown>0 and secs>1: ctext(d,x+px/2,y+(px-27)/2,str(math.ceil(secs)),bold(20),IVORY,1,2)
    ctext(d,x+px/2,y+px+4,'RB' if pad else 'Maj',sans(18),IVORY,0.9,1)

def wave_line(layer,title,sub=None,copper=False):
    d=ImageDraw.Draw(layer)
    tw,th=ctext(d,W/2,22,title,corm(34),COPPER if copper else IVORY)
    rule(layer,W/2,22+th+6,tw+60,STEEL,0.5)
    if sub: ctext(ImageDraw.Draw(layer),W/2,22+th+12,sub,sans(20),DIM)

def boss_bar(layer,name,shown,trail,phase,anchors,filling=False,burst=None,stagger=None,stun=False):
    d=ImageDraw.Draw(layer); top=6
    nw,nh=tsize(d,name,corm(30)); text(d,W/2-nw/2,top,name,corm(30),BNAME,1,2,2)
    w,h=720,26; x0=W/2-w/2; strip=top+nh+2; y0=strip+22; ins=3; iw=w-2*ins
    sf=sans(18)
    if anchors: text(d,x0+h/2,strip,'PHASE '+['I','II','III'][phase-1],sf,BTRAIL,1,1.5,2)
    pct='%d %%'%math.ceil(shown*100-1e-4); text(d,x0+w-h/2-tsize(d,pct,sf)[0],strip,pct,sf,BTRAIL,1,1.5,2)
    def shape(x,y,ww,hh,i):
        cap=hh/2; t=y+i; b=y+hh-i; m=y+hh/2
        return [(x+i,m),(x+cap+i*0.4,t),(x+ww-cap-i*0.4,t),(x+ww-i,m),(x+ww-cap-i*0.4,b),(x+cap+i*0.4,b)]
    def clip(poly,a,b):
        def side(P,X,g):
            R=[]
            for j in range(len(P)):
                p,q=P[j],P[(j+1)%len(P)]; pi=(p[0]>=X) if g else (p[0]<=X); qi=(q[0]>=X) if g else (q[0]<=X)
                if pi: R.append(p)
                if pi!=qi and p[0]!=q[0]: u=(X-p[0])/(q[0]-p[0]); R.append((X,p[1]+(q[1]-p[1])*u))
            return R
        return side(side(poly,a,True),b,False) if b>a else []
    def fillpoly(poly,c,a):
        if len(poly)<3: return
        m=Image.new('RGBA',(W,H),(0,0,0,0)); ImageDraw.Draw(m).polygon(poly,fill=c+(int(255*a),)); layer.alpha_composite(m)
    fillpoly(shape(x0-3,y0-3,w+6,h+6,0),(0,0,0),0.55); fillpoly(shape(x0,y0,w,h,0),BBACK,1)
    fw=iw*shown; inner=shape(x0,y0,w,h,ins); left=x0+ins
    if trail>shown: fillpoly(clip(inner,left+fw,left+iw*trail),BTRAIL,0.9)
    top_c=tuple(int(BFILL[j]+(BTOP[j]-BFILL[j])*0.45) for j in range(3))
    fp=clip(inner,left,left+fw)
    if len(fp)>=3:
        g=Image.new('RGBA',(W,H),(0,0,0,0)); grad(g,x0,y0,w,h,False,[(0,top_c+(255,)),(0.5,BFILL+(255,)),(1,k(BFILL,0.7)+(255,))])
        mk=Image.new('L',(W,H),0); ImageDraw.Draw(mk).polygon(fp,fill=255)
        cut=Image.new('RGBA',(W,H),(0,0,0,0)); cut.paste(g,(0,0),mk); layer.alpha_composite(cut)
    d=ImageDraw.Draw(layer); fr=min(left+fw,x0+w-h/2)
    if fr>x0+h/2: rect(d,x0+h/2,y0+ins+1,fr-x0-h/2,2,(255,217,191),0.55)
    if filling:
        rect(d,left+fw-1,y0+ins,3,h-2*ins,(255,242,217),0.95)
    for i in range(1,10):
        tx=left+iw*i/10
        if x0+h/2<tx<x0+w-h/2: rect(d,tx,y0+h-ins-4,1,4,(0,0,0),0.45)
    o=shape(x0,y0,w,h,0); d.line(o+[o[0]],fill=BFRAME+(255,),width=2)
    for i,a in enumerate(anchors):
        mx=x0+ins+iw*a; crossed=i<phase-1; col=(89,82,77) if crossed else BTRAIL
        rect(d,mx-2,y0+1,4,h-2,(0,0,0),0.7); rect(d,mx-1,y0+1,2,h-2,col,1)
        for yy in (y0,y0+h):
            diamond(d,mx,yy,6,(0,0,0),0.8); diamond(d,mx,yy,4.5,col if crossed else tuple(int(BFILL[j]+(BTRAIL[j]-BFILL[j])*0.6) for j in range(3)),1)
        if burst is not None:
            kk=1-burst; diamond(d,mx,y0+h/2,6+34*kk,tuple(int(BFILL[j]+(255-BFILL[j])*0.4) for j in range(3)),burst,3)
    if stagger is not None:
        top2=y0+h+10; lf=sans(18); cap='Déséquilibre'; cw2,ch2=tsize(d,cap,lf); sw,shh=520,12; rw=cw2+8+sw; xx=W/2-rw/2
        rowh=max(ch2,shh); text(d,xx,top2+(rowh-ch2)/2-3,cap,lf,IVORY,0.9,1,1)
        bx=xx+cw2+8; by=top2+(rowh-shh)/2
        rect(d,bx-1,by-1,sw+2,shh+2,(0,0,0),0.6); rect(d,bx,by,sw,shh,BBACK,0.9)
        rect(d,bx,by,sw*(1 if stun else stagger),shh,(255,255,255) if stun else BTRAIL,1)
        frame(d,bx,by,sw,shh,1,BFRAME,0.7)
        if stun: ctext(d,W/2,top2+rowh+4,'ÉTOURDI',corm(20),(255,255,255),1,2)

def banner(layer,t,s,c,lc,top=106,scale=1.0,px=40):
    d3=ImageDraw.Draw(layer)
    tf=corm(px*scale); sf=sans(19); tw,th=tsize(d3,t,corm(px)); sh=(tsize(d3,s,sf)[1]+4) if s else 0
    pad=18; bh2=th+sh+2*pad; bw=max(tw+420,760)
    grad(layer,W/2-bw/2,top,bw,bh2,True,[(0,INK+(0,)),(0.25,INK+(184,)),(0.75,INK+(184,)),(1,INK+(0,))])
    rule(layer,W/2,top,bw*0.8,lc,0.75); rule(layer,W/2,top+bh2,bw*0.8,lc,0.75)
    d3=ImageDraw.Draw(layer); ctext(d3,W/2,top+pad,t,tf,c,1,3)
    if s: ctext(d3,W/2,top+pad+th+4,s,sf,IVORY,0.9)

def scene(im,fn):
    return over(im,lambda d,layer: fn(layer))

RAR={'commun':((154,160,166),(110,116,123),'COMMUN',0),'rare':((61,123,255),(110,116,123),'RARE',1),'super_rare':((163,91,255),(169,155,196),'SUPER RARE',2),
     'epique':((255,63,164),(169,155,196),'ÉPIQUE',3),'legendaire':((255,201,60),(184,151,90),'LÉGENDAIRE',4),'unique':((244,238,255),(184,151,90),'UNIQUE',5)}
def perimeter(x,y,w,h,t):
    P=2*(w+h); dd=(t%1.0)*P
    if dd<w: return (x+dd,y)
    dd-=w
    if dd<h: return (x+w,y+dd)
    dd-=h
    if dd<w: return (x+w-dd,y+h)
    dd-=w; return (x,y+h-dd)
def cards(im,title,items,sel,locked=False,pressed=False,progress=1.0,clock=1.3):
    def fn(d,layer):
        rect(d,0,0,W,H,INK,0.58)
        grad(layer,0,0,W,H,False,[(0,INK+(140,)),(0.35,INK+(0,)),(0.7,INK+(0,)),(1,INK+(153,))])
        d=ImageDraw.Draw(layer)
        tw,th=ctext(d,W/2,64,title,corm(64),IVORY,1,3); rule(layer,W/2,64+th+10,tw+240,STEEL,0.6)
        n=len(items); cw,chh,gap=330,450,40; row=n*cw+(n-1)*gap
        for i,(name,rar,effs,tags) in enumerate(items):
            rc,fc,lab,rank=RAR[rar]; x=W/2-row/2+i*(cw+gap); y=190-(14 if i==sel else 0)
            dim=0.6 if locked else 1
            if i==sel:
                for kk in range(8):
                    u=1-(kk+0.5)/8; off=22/8*(kk+1); a=0.30*u*u
                    dd=ImageDraw.Draw(layer); frame(dd,x-off,y-off,cw+2*off,chh+2*off,22/8,rc,a)
            d=ImageDraw.Draw(layer)
            rect(d,x,y,cw,chh,INK,0.94)
            grad(layer,x,y,cw,chh,False,[(0,STEEL+(13,)),(0.42,STEEL+(0,)),(1,(0,0,0,89))])
            d=ImageDraw.Draw(layer)
            if locked: rect(d,x,y,cw,chh,(0,0,0),0.25)
            fcol=tuple(int(fc[j]+(255-fc[j])*(0.35 if i==sel else 0)) for j in range(3))
            frame(d,x,y,cw,chh,2,fcol,(1 if i==sel else 0.75)*dim); frame(d,x+6,y+6,cw-12,chh-12,1,fc,0.28)
            cc=tuple(int(fc[j]+(255-fc[j])*0.25) for j in range(3))
            for kx in (0,1):
                for ky in (0,1):
                    X=x+cw-18 if kx else x; Y=y+chh-4 if ky else y; rect(d,X,Y,18,4,cc,dim)
                    X2=x+cw-4 if kx else x; Y2=y+chh-18 if ky else y; rect(d,X2,Y2,4,18,cc,dim)
            if rar=='unique':
                import colorsys
                head=clock*0.22
                for pas,th2,al in ((0,9,0.25),(1,3,1.0)):
                    for arm in (0,1):
                        for s_ in range(40):
                            u0=s_/40; u1=(s_+1)/40
                            p0=perimeter(x,y,cw,chh,head+arm*0.5-u0*0.16); p1=perimeter(x,y,cw,chh,head+arm*0.5-u1*0.16)
                            hue=(head*1.7+u0*0.6+arm*0.5)%1; r_,g_,b_=colorsys.hsv_to_rgb(hue,150/255,1)
                            d.line([p0,p1],fill=(int(r_*255),int(g_*255),int(b_*255),int(255*al*(1-u0)**2)),width=th2)
            grad(layer,x+8,y+8,cw-16,128,False,[(0,rc+(0,)),(0.5,rc+(int(20*dim),)),(1,rc+(0,))]); d=ImageDraw.Draw(layer)
            ex,ey=x+cw/2,y+74-(4 if i==sel else 0); er=38+(3 if i==sel else 0)
            diamond(d,ex,ey,er,fc,0.9*dim,2); diamond(d,ex,ey,er*0.62,rc,0.8*dim,1); diamond(d,ex,ey,er*0.26,tuple(int(rc[j]+(255-rc[j])*0.3) for j in range(3)),dim)
            d.line([(ex-er*1.9,ey),(ex-er*1.15,ey)],fill=fc+(153,),width=1); d.line([(ex+er*1.15,ey),(ex+er*1.9,ey)],fill=fc+(153,),width=1)
            sf=semi(18); key='[%d]'%(i+1); kw,kh=tsize(d,key,sf); lw,_=tsize(d,lab,sf); pw=6*8+5*4
            lx=x+cw/2-(kw+12+pw+12+lw)/2; ly=y+124
            text(d,lx,ly,key,sf,rc,dim,1); lx+=kw+12
            for kk in range(6):
                px=lx+kk*12; py=ly+(kh-8)/2+2
                if kk<=rank: rect(d,px,py,8,8,rc,dim)
                else: frame(d,px,py,8,8,1,rc,0.5*dim)
            lx+=pw+12; text(d,lx,ly,lab,sf,rc,dim,1)
            yy=ly+kh+16
            for ln in wrap(d,name,corm(32),cw-48)[:2]:
                ctext(d,x+cw/2,yy,ln,corm(32),IVORY,0.8 if locked else 1,1); yy+=32*1.05
            if tags:
                yy+=6; _,h2=ctext(d,x+cw/2,yy,'  ·  '.join(tags),sf,STEEL,0.9*dim,1); yy+=h2
            yy+=10; rule(layer,x+cw/2,yy,cw*0.6,fc,0.5); d=ImageDraw.Draw(layer); yy+=14
            bottom=y+chh-54
            for fs in (20,18):
                lh=fs*1.3; lines=[]; hidden=0; used=0
                for e_i,e in enumerate(effs):
                    wl=wrap(d,e,sans(fs),cw-52); need=len(wl)*lh+4; res=lh if e_i+1<len(effs) else 0
                    if used+need+res>bottom-yy: hidden=len(effs)-e_i; break
                    lines+=wl+['']; used+=need
                if hidden==0: break
            for ln in lines:
                if not ln: yy+=4; continue
                ctext(d,x+cw/2,yy,ln,sans(fs),IVORY,0.92*(0.8 if locked else 1),1); yy+=lh
            if hidden: ctext(d,x+cw/2,yy,'… +%d effets (détail dessous)'%hidden,sans(fs),STEEL,1,1)
            ctext(d,x+cw/2,y+chh-44,'Nouveau',sf,STEEL,1,1)
        # détail de la carte visée
        y=190+450+22
        eff='  ·  '.join(items[sel][2]); f=sans(20); lines=wrap(d,eff,f,1100-40)[:3]; lh=20/0.75*0.75*1.25*1.333
        hh=len(lines)*25+18
        grad(layer,W/2-550,y,1100,hh,True,[(0,INK+(0,)),(0.15,INK+(204,)),(0.85,INK+(204,)),(1,INK+(0,))]); d=ImageDraw.Draw(layer)
        for i,ln in enumerate(lines): ctext(d,W/2,y+9+i*25,ln,f,IVORY,0.95,1)
        y+=hh+14
        if locked:
            rect(d,W/2-110,y,220,2,DIM,0.35); rect(d,W/2-110,y,int(220*progress),2,STEEL,0.9)
        y+=10
        if locked and pressed: hint,c,a='Arrête de cliquer pour choisir…',IVORY,1
        else: hint,c,a='Clic ou touches 1 / 2 / 3 pour choisir',DIM,(0.6 if locked else 1)
        ctext(d,W/2,y,hint,semi(19),c,a,1)
    return over(im,fn)

bg=sys.argv[1]; outdir=sys.argv[2]
im=base(bg)
def s1(L):
    vitals(L,54,100,0.70); dash(L,0.0); wave_line(L,'Vague 3 / 3'); banner(L,'VAGUE 3','Dernière vague avant le boss !',IVORY,STEEL)
scene(im,s1).convert('RGB').save(outdir+'/emu-hud-vague.png')
def s2(L):
    edges(L,0.5); hurt_arc(L,math.radians(150),0.75); vitals(L,22,100,0.29,0.6); dash(L,0.45,2.2)
    boss_bar(L,'LE CONTREMAÎTRE',0.42,0.50,2,[0.5],burst=0.4,stagger=1.0,stun=True)
scene(im,s2).convert('RGB').save(outdir+'/emu-hud-boss-vie-basse.png')
def s3(L):
    vitals(L,81,100,0.81); dash(L,0.0,pad=True); boss_bar(L,'LE CONTREMAÎTRE',0.62,0.62,1,[0.5],filling=True,stagger=0.0)
    banner(L,'LE CONTREMAÎTRE','Maître des presses de la Fonderie',COPPER,COPPER,top=150)
scene(im,s3).convert('RGB').save(outdir+'/emu-hud-boss-arrivee.png')
def s5(L):
    vitals(L,63,100,0.71); dash(L,0.0); boss_bar(L,'LE CONTREMAÎTRE',0.49,0.55,2,[0.5],burst=0.8,stagger=0.35)
    banner(L,'PHASE II','LE CONTREMAÎTRE',COPPER,COPPER,top=150)
scene(im,s5).convert('RGB').save(outdir+'/emu-hud-boss-phase.png')
def s4(L):
    vitals(L,100,100,1.0); dash(L,0.0); wave_line(L,'Prépare-toi…','0:04')
scene(im,s4).convert('RGB').save(outdir+'/emu-hud-preparation.png')
def shade(layer,top,w,h):
    w+=160; grad(layer,W/2-w/2,top-5,w,h+10,True,[(0,INK+(0,)),(0.2,INK+(178,)),(0.8,INK+(178,)),(1,INK+(0,))])
def lesson(layer,top,line):
    # BSHudGuides::PaintLesson : 860 px au plus, 86 % de l'écran au plus, trois lignes
    d=ImageDraw.Draw(layer); f=sans(21); rows=wrap(d,line,f,min(860,W*0.86))[:3]; shade(layer,top,860,21*1.3*len(rows))
    for i,ln in enumerate(rows): ctext(d,W/2,top+i*21*1.3,ln,f,IVORY,0.95)
def s6(L):
    # K.O. en solo : le bandeau au même endroit que PaintDown (42 % de la hauteur), la leçon dessous
    edges(L,0,0.5); vitals(L,0,100,0.0); top=H*0.42
    banner(L,'K.O.','Retour dans 5 s  ·  Encore 2 vies',LOW,LOW,top=top,px=66)
    lesson(L,top+164,"Un Faucheur t'a eu. Il fonce tout droit : esquive de côté, puis frappe.")
scene(im,s6).convert('RGB').save(outdir+'/emu-hud-ko.png')
def s7(L):
    # Entre deux vagues : la ligne de vague, puis PaintComing (ivoire 21 px, règle 19 px sur son voile)
    vitals(L,81,100,0.81); dash(L,0.0); d=ImageDraw.Draw(L)
    _,th=ctext(d,W/2,24,'Vague suivante dans 6 s',corm(30),IVORY); rule(L,W/2,24+th+4,260,STEEL,0.6); y=24+th+10
    ctext(ImageDraw.Draw(L),W/2,y,"À partir d'ici : Faucheur, Pétard",sans(21),IVORY,0.95)
    rule_="Un Faucheur t'a eu la dernière fois. Il fonce tout droit : esquive de côté, puis frappe."
    shade(L,y+34,tsize(ImageDraw.Draw(L),rule_,sans(19))[0],24); ctext(ImageDraw.Draw(L),W/2,y+34,rule_,sans(19),IVORY,0.9)
scene(im,s7).convert('RGB').save(outdir+'/emu-hud-pause-nouveaux.png')
items=[('Lame de renfort','epique',['Lance une lame boomerang de plus en éventail.','Jusqu’à 4 exemplaires.'],['ATTAQUE']),
       ('Cape du Dernier Souffle','legendaire',['Un coup mortel te laisse à 1 PV et repousse tout ; 4 s où tes coups te soignent.','Se recharge en 30 éliminations.'],[]),
       ('Œil du Chasseur','super_rare',['+20 % de chance de critique, critiques +50 % plus forts.'],['CRITIQUE'])]
# Sous les cartes, le HUD de combat est effacé (fondu de 0,15 s) : on ne le dessine pas
cards(im,'NIVEAU 2 !',items,1).convert('RGB').save(outdir+'/emu-cartes.png')
uitems=[items[0],('Œil du Chasseur','super_rare',['+20 % de chance de critique, critiques +50 % plus forts.'],['CRITIQUE']),
        ('Cœur de la Faille (aperçu)','unique',['+18 % de dégâts','+12 % de vitesse d\'attaque','+8 % de chances de coup critique',
         'Les coups critiques ouvrent une petite faille qui frappe les ennemis proches','+40 PV max'],['FAILLE','CRITIQUE','ATTAQUE'])]
cards(im,'NIVEAU 5 !',uitems,2,locked=True,pressed=True,progress=0.45).convert('RGB').save(outdir+'/emu-cartes-unique-verrou.png')
