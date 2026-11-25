# Planche de validation v5 (PIL) : python3 planche_validation.py
from PIL import Image, ImageDraw, ImageFont
import os
D=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); R=D+'/renders/'; R4=D+'/../fantassin-v4/renders/'
Wd=2400; BG=(34,36,40); rows=[]
F=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',26); Fs=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',20)
def row(title,ims,h,labels=None):
    ims=[i.convert('RGB') for i in ims]; ims=[i.resize((max(1,int(i.width*h/i.height)),h),Image.LANCZOS) for i in ims]
    tot=sum(i.width for i in ims)+8*(len(ims)-1)
    if tot>Wd:
        k=Wd/tot; h=int(h*k); ims=[i.resize((max(1,int(i.width*k)),h),Image.LANCZOS) for i in ims]; tot=sum(i.width for i in ims)+8*(len(ims)-1)
    c=Image.new('RGB',(Wd,h+44),BG); d=ImageDraw.Draw(c); d.text((12,8),title,fill=(235,235,235),font=F); x=(Wd-tot)//2
    for k,i in enumerate(ims):
        c.paste(i,(x,44))
        if labels: d.text((x+8,50),labels[k],fill=(255,230,120),font=Fs)
        x+=i.width+8
    rows.append(c)
O=lambda n: Image.open(R+n+'.png'); O4=lambda n: Image.open(R4+n+'.png')
ref=Image.open(D+'/../../design/art/concepts/chr_fantassin_turnaround_face_dos.png'); sp=Image.open(D+'/ref/splash_art_final.png')
row('Références : splash art final (prioritaire pour allure, visage, ambiance) · planche face/dos · v5 caméra basse 3/4',[sp,ref,O('v_splash')],760,['splash art final','planche','v5'])
tete=ref.crop((385,5,505,135)); st=sp.crop((400,20,700,300))
row('Tête : splash art · planche · v4 · v5 (portrait, visage, mâchoire)',[st,tete,O4('g_portrait'),O4('g_visage'),O('g_portrait'),O('g_visage'),O('g_machoire')],480,['splash','planche','v4 portrait','v4 visage','v5 portrait','v5 visage','v5 mâchoire'])
row('Cheveux v5 (3 280 triangles, 410 cartes, 4 couches) : profil · dos · 3/4',[ref.crop((1170,5,1290,135)),O('h5_s'),O('h5_b'),O('h5_q2')],480,['planche dos','profil','dos','3/4'])
rf=ref.crop((34,0,854,819)); rb=ref.crop((821,0,1641,819))
row('Pose de la planche, caméra orthographique identique — IoU v5 face 0,837 · dos 0,836 (v4 : 0,830 / 0,832 ; cible 0,88 non atteinte)',[rf,O4('v_planche_face'),O('v_planche_face'),O('ovF_face'),rb,O4('v_planche_dos'),O('v_planche_dos'),O('ovF_dos')],480,['planche','v4','v5','écart v5','planche dos','v4','v5','écart v5'])
row('Quatre vues v5 (pose de garde) · épaulière · main',[O('v_face'),O('v_34'),O('v_profil'),O('v_dos'),O('g_epauliere'),O('g_epauliere_dos'),O('g_main')],620,['face','3/4','profil','dos','épaulière','épaulière dos','main'])
xs=sorted(f[:-4] for f in os.listdir(R) if f.startswith('x_'))
row('Poses extrêmes v5',[O(n) for n in xs],470,[n.split('_',2)[2]+(' (cape pilotée)' if ('accroupi' in n or 'fente' in n) else '') for n in xs])
g=Image.open(D+'/godot_studio.jpg'); w,h=g.size; g=g.crop((0,int(h*0.30),w,int(h*0.70)))
row("Godot 4.7.2 — ancien · v4 · v5 (idle) · v5 (attack_1) · v5 (dos) · v5 (run), clips du jeu appliqués par nom d'os",[g],700)
row('Arène du jeu (Godot) — à gauche le modèle actuel du jeu, à droite la v5',[Image.open(D+'/godot_arene.jpg')],900)
H=sum(r.height for r in rows); out=Image.new('RGB',(Wd,H),BG); y=0
for r in rows: out.paste(r,(0,y)); y+=r.height
out.save(D+'/fantassin-v5-validation.jpg',quality=88); print(out.size)
