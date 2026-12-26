"""Aperçu, sans Unreal, des SEULES lignes du HUD que le moteur écrit lui-même : bandeau du K.O. et sa leçon (BSMatchHud::PaintDown,
BSHudGuides::PaintLesson), « À partir d'ici » entre deux vagues (BSHudGuides::PaintComing). Mesures, polices et couleurs recopiées
à la main : à remettre à jour si ces fonctions changent. Ce n'est PAS une capture.

Tout le reste du HUD (lame de vie, compétences, barre du boss, vies des ennemis, Débordement) se voit dans le vrai dessin du jeu :
	BS_MENU_DUMP=/tmp/hud BS_PVP_DUMP=/tmp/hud bash unreal/tools/cloud-tests/run.sh interface pvp
	python3 unreal/tools/menu_previews.py /tmp/hud sortie/ --fond image.png hud_foule_1920 hud_boss_1920
	python3 unreal/tools/pvp_previews.py /tmp/hud sortie/ --fond image.png pvp_foule
Usage : python3 unreal/tools/hud_emulation.py <fond 16:9> <dossier de sortie>
"""
import os
import sys
from PIL import Image, ImageDraw, ImageFont
ROOT=os.path.abspath(os.path.join(os.path.dirname(__file__),'..','..'))+'/'
U=ROOT+'unreal/BestSlayer/Fonts/'
def corm(px): return ImageFont.truetype(U+'Cormorant-SemiBold.ttf',int(px))
def sans(px): return ImageFont.truetype(U+'SourceSans3-Body.ttf',int(px))
INK=(8,12,18); IVORY=(236,230,218); STEEL=(158,198,206); LOW=(224,51,31)
W,H=1920,1080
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


def banner(layer,t,s,c,lc,top=106,scale=1.0,px=40):
    d3=ImageDraw.Draw(layer)
    tf=corm(px*scale); sf=sans(19); tw,th=tsize(d3,t,corm(px)); sh=(tsize(d3,s,sf)[1]+4) if s else 0
    pad=18; bh2=th+sh+2*pad; bw=max(tw+420,760)
    grad(layer,W/2-bw/2,top,bw,bh2,True,[(0,INK+(0,)),(0.25,INK+(184,)),(0.75,INK+(184,)),(1,INK+(0,))])
    rule(layer,W/2,top,bw*0.8,lc,0.75); rule(layer,W/2,top+bh2,bw*0.8,lc,0.75)
    d3=ImageDraw.Draw(layer); ctext(d3,W/2,top+pad,t,tf,c,1,3)
    if s: ctext(d3,W/2,top+pad+th+4,s,sf,IVORY,0.9)

def scene(im,fn):
    layer=Image.new('RGBA',im.size,(0,0,0,0)); fn(layer); return Image.alpha_composite(im,layer)

bg=sys.argv[1]; outdir=sys.argv[2]
os.makedirs(outdir,exist_ok=True)
im=Image.open(bg).convert('RGBA').resize((W,H))
def shade(layer,top,w,h):
    w+=160; grad(layer,W/2-w/2,top-5,w,h+10,True,[(0,INK+(0,)),(0.2,INK+(178,)),(0.8,INK+(178,)),(1,INK+(0,))])
def lesson(layer,top,line):
    # BSHudGuides::PaintLesson : 860 px au plus, 86 % de l'écran au plus, trois lignes
    d=ImageDraw.Draw(layer); f=sans(21); rows=wrap(d,line,f,min(860,W*0.86))[:3]; shade(layer,top,860,21*1.3*len(rows))
    for i,ln in enumerate(rows): ctext(d,W/2,top+i*21*1.3,ln,f,IVORY,0.95)
def s6(L):
    # K.O. en solo : le bandeau au même endroit que PaintDown (42 % de la hauteur), la leçon dessous
    top=H*0.42
    banner(L,'K.O.','Retour dans 5 s  ·  Encore 2 vies',LOW,LOW,top=top,px=66)
    lesson(L,top+164,"Un Faucheur t'a eu. Il fonce tout droit : esquive de côté, puis frappe.")
scene(im,s6).convert('RGB').save(outdir+'/emu-hud-ko.png')
def s7(L):
    # Entre deux vagues : la ligne de vague, puis PaintComing (ivoire 21 px, règle 19 px sur son voile)
    d=ImageDraw.Draw(L)
    _,th=ctext(d,W/2,24,'Vague suivante dans 6 s',corm(30),IVORY); rule(L,W/2,24+th+4,260,STEEL,0.6); y=24+th+10
    ctext(ImageDraw.Draw(L),W/2,y,"À partir d'ici : Faucheur, Pétard",sans(21),IVORY,0.95)
    rule_="Un Faucheur t'a eu la dernière fois. Il fonce tout droit : esquive de côté, puis frappe."
    shade(L,y+34,tsize(ImageDraw.Draw(L),rule_,sans(19))[0],24); ctext(ImageDraw.Draw(L),W/2,y+34,rule_,sans(19),IVORY,0.9)
scene(im,s7).convert('RGB').save(outdir+'/emu-hud-pause-nouveaux.png')
