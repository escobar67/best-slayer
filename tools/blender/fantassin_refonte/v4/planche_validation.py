# Planche de validation v4 (PIL) : python3 planche_validation.py
from PIL import Image, ImageDraw, ImageFont
import os
D=os.path.dirname(os.path.dirname(os.path.abspath(__file__))); R=D+'/renders/'
Wd=2400; BG=(34,36,40); rows=[]
try: F=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans-Bold.ttf',26); Fs=ImageFont.truetype('/usr/share/fonts/truetype/dejavu/DejaVuSans.ttf',20)
except Exception: F=Fs=ImageFont.load_default()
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
O=lambda n: Image.open(R+n+'.png')
ref=Image.open(D+'/../../design/art/concepts/chr_fantassin_turnaround_face_dos.png')
row('Référence officielle (planche face / dos)',[ref],700)
rf=ref.crop((34,0,854,819)); rb=ref.crop((821,0,1641,819))
row('Pose de la planche, caméra orthographique identique — IoU face 0,830 · dos 0,832 (v3 : 0,813 / 0,826 ; cible 0,90 non atteinte)',
    [rf,O('v_planche_face'),O('ovF_face'),rb,O('v_planche_dos'),O('ovF_dos')],560,['planche face','v4 face','vert = commun · rouge = v4 seul · bleu = planche seule','planche dos','v4 dos','écart dos'])
row('Quatre vues (pose de garde)',[O('v_face'),O('v_34'),O('v_profil'),O('v_dos')],760,['face','3/4','profil','dos'])
row('Portrait et gros plans',[O('g_portrait'),O('g_visage'),O('g_machoire'),O('g_main'),O('g_epauliere'),O('g_epauliere_dos')],520,['portrait','visage','mâchoire','main','épaulière','épaulière dos'])
row('Poses extrêmes',[O(n) for n in ('x_T_0','x_bras_leves_1','x_bras_leves_8','x_bras_avant_2','x_accroupi_3','x_fente_4','x_torsion_5','x_coudes_6','x_poings_7')],470,
    ['bras en croix','bras levés','bras levés (dos)','bras en avant','accroupi (cape pilotée)','fente (cape pilotée)','torsion','coudes pliés','poings'])
g=Image.open(D+'/godot_studio.jpg'); w,h=g.size; g=g.crop((0,int(h*0.30),w,int(h*0.70)))
row('Godot 4.7.2 — ancien · v3 · v4 (idle) · v4 (attack_1) · v4 (dos) · v4 (run), clips du jeu appliqués par nom d\'os',[g],700)
row('Arène du jeu (Godot) — à gauche le modèle actuel du jeu, à droite la v4',[Image.open(D+'/godot_arene.jpg')],900)
H=sum(r.height for r in rows); out=Image.new('RGB',(Wd,H),BG); y=0
for r in rows: out.paste(r,(0,y)); y+=r.height
out.save(D+'/fantassin-v4-validation.jpg',quality=88); print(out.size)
