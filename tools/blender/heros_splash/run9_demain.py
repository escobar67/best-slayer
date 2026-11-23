import os, sys, math, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from heroes_fb import Hero, UP, REP, sstep
from PIL import Image, ImageDraw
from scipy import ndimage as ndi
from build_hero import poly_mask, save
R_Y = "(r>0.45)&(g>0.45)&(b<0.38)&(g>r*0.9)"        # jaune-vert de la veste et des bandes
R_W = "(mx>0.55)&(sat<0.25)"                       # pièces claires (ceinture, sneakers, bandes beiges)
# Squelette aux proportions du dessin (2026-11-23) : le bassin du squelette d'origine était sous l'entrejambe du dessin, d'où des
# jambes courtes et un buste trop long. Hauteurs lues sur la planche (entrejambe 322 px, genou 457 px, cheville 612 px).
# Axe du personnage : 328 px (visage, fermeture, entrejambe), et non 315 (milieu des deux mains : le bras droit est dessiné plus
# long). Avec 315 les épaules du squelette étaient à 43 cm l'une de l'autre ; le dessin, bras baissés, en montre 33.
OS = {"Hips": (0.0, 1.135), "Spine": (0.0, 1.250), "Spine2": (0.0, 1.420)}
for _g, _s in (("Left", 1.0), ("Right", -1.0)):
    OS.update({_g + "UpLeg": (_s * 0.085, 1.115), _g + "Leg": (_s * 0.080, 0.618), _g + "Foot": (_s * 0.072, 0.128),
               _g + "Arm": (_s * 0.165, 1.580), _g + "ForeArm": (_s * 0.410, 1.578), _g + "Hand": (_s * 0.650, 1.598)})
cfg = dict(os=OS, body_ref=UP + "design/art/trellis/demain9_tpose_face.png", body_tw=1024, image=UP + "design/art/concepts/chr_demain_9_poses_v1.png", rig="demain_9", mesh="Demain9", axis=328, feet=660, top=18, height=1.954, back_axis=880,
    head=dict(neck_rz=0.05, side_smooth=6, mouth_smooth=dict(r=0.014, n=10), targets={"asian-female-young": 0.6, "caucasian-female-young": 0.4, "universal-female-young-averagemuscle-minweight": 0.7, "head-oval": 0.2}, eyeL=(338.7, 60.3), eyeR=(319.2, 60.3), chin=91, cut=0.3, center_x=True, neck_fwd=0.010, dz=0.025,
        ref=dict(path=UP + "design/art/trellis/demain9_tpose_face.png", eyeL=(535.6, 257.0), eyeR=(500.6, 256.9), lm=REP + "demain.json", mh=REP + "mh_demain.npz", hair_rule="(lum < 0.30) & (sat < 0.55)",
                 pose=(0, 0, 0), aniso=True, pose_limit=(30, 10, 6), anchor_gap=0.04, front_z0=-0.04, front_fade=0.06, nose=0, mouth=0, chin=313),
        face=dict(delight=0.6, iris_follow=0.6, skin=[0.66, 0.50, 0.42], warm=[1.0, 1.0, 1.0], blush=0.0, detail=0.0, eyes_paint=False, iris=[0.30, 0.19, 0.10],
                  proj_alpha=1.0, proj_oval=(0.12, 0.16, 0.15), proj_tone=0.0, proj_fz=0.35, jaw_cut=True, front_min=0.0, back_fill='auto', back_fill_down=0.30, lid=0.24, lash=0.05, iris_r=0.47, sclera=(0.80, 0.76, 0.72))),
    hands=dict(wrist_r=(92, 142), tip_r=26, wrist_l=(540, 142), tip_l=598), glow=0.0,
    repaint=[([[274,488],[313,488],[313,630],[274,630]], [0.07, 0.07, 0.08]), ([[318,488],[358,488],[358,630],[318,630]], [0.07, 0.07, 0.08])], body_gain=0.75, no_skin=["torse", "bras_d", "jambe_d", "jambe_g"], relief=[dict(rule=R_Y, amount=0.003), dict(rule=R_W, amount=0.003)])
h = Hero(cfg, sys.argv[1]); J = h.Jpx
c_ = h.A[120:140, 395:440].reshape(-1, 3); sat_ = (c_.max(1) - c_.min(1)) / np.maximum(c_.max(1), 1e-4); skin = np.median(c_[sat_ > 0.18], 0); print("peau", (skin * 255).round())
h.tile("peau", skin); h.tile("gant", [0.06, 0.06, 0.07]); h.tile("gant_bout", [0.62, 0.66, 0.30])
# haut du gabarit : la ligne d'épaule du dessin (trapèze qui monte vers le col, 350,116 -> 372,121), sinon le cou paraît long
h.loft_y("torse", [[316,112],[340,112],[350,116],[372,121],[379,131],[378,160],[366,200],[368,240],[378,262],[386,300],[272,300],[272,262],[274,240],[264,200],[252,160],[250,130],[262,121],[306,116]],
         2.6, [[116,0.75],[118,0.68],[140,0.55],[200,0.62],[250,0.66],[300,0.72]], ["Hips","Spine","Spine2","Neck"], J["Head"], k=64)
h.loft_x("bras_d", [[264,104],[264,172],[94,172],[94,110]], 92, -1, 0.95, ["RightArm","RightForeArm","RightHand"], (26,142))
h.loft_x("bras_g", [[366,110],[366,168],[542,168],[542,114]], 540, 1, 0.95, ["LeftArm","LeftForeArm","LeftHand"], (598,142))
# Jambes : silhouette de la jambe gauche du dessin (la droite est cachée par le pan holographique), sans les lames de cristal ;
# la jambe droite est son miroir autour de l'entrejambe (x = 328 px).
# Relevé sur la planche agrandie (2026-11-23) : cuisse pleine, genou serré, mollet marqué, cheville de 5 cm. L'ancien relevé
# était 10 à 25 % trop étroit sous le genou (les lames de cristal cachent le bord du tibia) : jambes en baguettes.
_JG = [(325, 330, 386), (340, 330, 388), (360, 333, 388), (380, 335, 388), (400, 337, 386), (420, 339, 384), (440, 341, 381), (460, 342, 377), (475, 343, 376),
       (490, 343, 379), (505, 344, 380), (520, 345, 378), (540, 347, 374), (560, 348, 371), (580, 349, 368), (600, 350, 366), (626, 350, 366)]
_pg = [[a, y] for y, a, b in _JG] + [[b, y] for y, a, b in reversed(_JG)]; _pd = [[656 - x, y] for x, y in _pg]
_rt = [[325,0.95],[400,0.95],[455,0.92],[500,1.0],[560,0.95],[626,1.0]]
h.loft_y("jambe_d", _pd, 2.4, _rt, ["RightUpLeg","RightLeg","RightFoot"], (J["RightFoot"][0], 626), k=48, use_fg=False, sm=3)
h.loft_y("jambe_g", _pg, 2.4, _rt, ["LeftUpLeg","LeftLeg","LeftFoot"], (J["LeftFoot"][0], 626), k=48, use_fg=False, sm=3)
h.build_body_mh(cibles={"asian-female-young": 0.6, "caucasian-female-young": 0.4, "universal-female-young-maxmuscle-averageweight": 1.0}, reperes=dict(cheville=612, genou=457, entrejambe=322, bras=dict(L=(380, 458, 525), R=(272, 185, 100))), cheville=0.93, epaule_max=1.6,
                jambes_dessin=True, jambes_miroir="L", relief_jambes=0.035, ligne_epaule=True, bras_dessin=True, relief_bras=0.02, bras_rond=True, bras_plafond=0.112,
                gants=dict(R=(150, [0.075, 0.075, 0.085])))      # bras droit : le gant noir remonte jusqu'au revers de la manche (vue bras baissés de la planche)      # relief court : la manche bouffe, l'avant-bras ganté reste fin ; cuisse, genou et mollet suivent le dessin
if os.environ.get("BS_CORPS_SEUL"): h.write_manifest(); sys.exit(0)
h.make_head()
# ---- cheveux : volume (coque dimensionnée sur les silhouettes) texturé par la référence, puis mèches arrêtées sur la silhouette de la référence
import face_fb, hair_fb
Yp = h.Y; h.hair_taper = 0.02
h.hair_shell([(0, ("eye", 7.0)), (30, ("eye", 6.5)), (60, ("eye", 4.5)), (90, ("eye", 1.0)), (120, ("eye", -3.0)), (150, ("eye", -6.0)), (180, ("eye", -7.0))],
             dict(front=0.3, back=0.7, min=0.003, max=0.007, max_top=0.009), curl=0.004, curl_freq=(160, 260, 400), subdiv=2, mat="coque", mat_uv="proj", hair_gain=0.6,
             proj_rule="(lum < 0.32) & (sat < 0.55)")
pal = hair_fb.palette_ref(h, n=8) if getattr(h, "REF", None) else hair_fb.palette(h, (280, 10, 380, 100), n=8)
pal = [list(np.array(q) * [1.12, 1.0, 0.90]) for q in pal]      # brun chaud de la planche (la référence, plus froide, donnait des cheveux gris-noir)
print("teintes cheveux", [list((np.array(p) * 255).round()) for p in pal])
# Coupe de la planche : mèches balayées vers le haut et l'arrière, pointes qui s'écartent sur les côtés, front en partie dégagé.
# (Avant : mèches tombantes, coupe au bol.)
cheveux = hair_fb.grow(h, dict(n=2800, overrun=0.03, seed=3, tone=0.95, whorl_gap=0.022, max_rise=0.05, hairline_eye=[(0, 7.0), (30, 6.5), (60, 4.5), (90, 1.0), (120, -3.0), (150, -6.0), (180, -7.0)],
                               cols=pal, whorl=[0.0, 0.12, -0.05], sweep=[-1.0, -0.25, 0.0], max_z=0.075, face_top=0.07, gravity=0.26, away=1.0,
                               length=(0.07, 0.18), width=0.012, step=0.005, noise=0.045, smooth=3.5, flick=0.026, layer_min=0.45, rise=3.0, vol_back=0.7, vol_front=0.7, vol_max=0.09, base_off=0.009,
                               wisp=0.28, front_up=1.0, front_z=0.02, front_maxy=0.10, use_ref=True, ref_max_y=300, max_py_back=86))
# ---- mains : gants noirs, bouts des doigts jaunes (dessin)
h.make_hands({1:(6,10,8), 2:(8,14,10), 3:(10,16,12), 4:(12,18,12), 5:(14,20,14)}, tiles={"main": "gant", "tip": "gant_bout"}, hs=1.04)
# ---- pan holographique et lames de cristal des tibias
def card(poly_px, z_front, z_back, curve=0.0):
    """Plaque fine tracée sur la vue de face, épaisseur prise entre z_front et z_back (mètres, repère interne)."""
    m = poly_mask(poly_px, h.W, h.H); ys, xs = np.where(m); x0, x1, y0, y1 = xs.min(), xs.max(), ys.min(), ys.max()
    step = 4; gx = np.arange(x0, x1 + 1, step); gy = np.arange(y0, y1 + 1, step); ins = m[np.ix_(gy, gx)]; vid = -np.ones(ins.shape, int); V = []; UV = []
    for j, i in zip(*np.where(ins)):
        px, py = gx[i], gy[j]; t = (px - x0) / max(1, x1 - x0)
        vid[j, i] = len(V); V.append((h.X(px), h.Y(py), z_front + (z_back - z_front) * t + curve * math.sin(math.pi * t))); UV.append(((px - x0) / (x1 - x0), 1 - (py - y0) / (y1 - y0)))
    F = []
    for j in range(ins.shape[0] - 1):
        for i in range(ins.shape[1] - 1):
            q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)]; qq = [vid[c] for c in q if ins[c]]
            if len(qq) >= 3: F.append(qq + [-1] * (4 - len(qq)))
    return np.array(V), np.array(F), np.array(UV, np.float32), (x0, y0, x1, y1)
pan_poly = [[300,258],[332,258],[325,300],[300,330],[285,380],[270,430],[258,480],[250,520],[232,480],[214,445],[205,410],[218,370],[240,330],[268,290]]
V, F, UV, box = card(pan_poly, 0.10, -0.06, 0.03)
UVc = UV[np.where(F >= 0, F, 0)]
w = np.zeros((len(V), len(h.B)), np.float32)
for i, y in enumerate(V[:, 1]):
    t = sstep((h.Y(300) - y) / (h.Y(300) - h.Y(480))); w[i, h.B.index("Hips")] = 1 - t * 0.6; w[i, h.B.index("RightUpLeg")] = t * 0.6
h.add_piece("pan", V, F, UVc, w, "holo", smooth=True)
x0, y0, x1, y1 = box; holo = h.A[y0:y1 + 1, x0:x1 + 1].copy(); save(holo, h.out + "/holo.png")
for side, poly, bone, zf, zb in (("d", [[277,492],[305,510],[305,570],[296,604],[283,575],[279,530]], "RightLeg", 0.012, 0.052), ("g", [[380,492],[353,510],[353,570],[361,604],[373,575],[377,530]], "LeftLeg", 0.052, 0.012)):
    V, F, UV, box = card(poly, zf, zb, 0.012); w = h.wone(len(V), bone)
    h.add_piece("cristal_" + side, V, F, UV[np.where(F >= 0, F, 0)], w, "cristal", smooth=False)
h.collar(134, 103, (0.060, 0.058), (0.053, 0.052), (0, 0), [0.04, 0.04, 0.045], piping=None, thick=0.005, zoff=0.045, flare=0.0, noise=0.02, name="col")      # col roulé noir (couvre le cou)
h.collar(129, 100, (0.068, 0.066), (0.084, 0.074), (24, 42), [0.50, 0.50, 0.24], piping=[0.05, 0.05, 0.055], thick=0.007, zoff=0.047, flare=0.014, noise=0.04, name="col2", proj=False)      # col montant jaune, ouvert devant
import plates_fb
pk = plates_fb.PlateKit(h)
pk.plate("ceinture", "torse", [[262,228],[372,228],[372,272],[262,272]], rule=R_W, gap=0.006, thick=0.010, bevel=0.008, os="Hips")
plaques = pk.bake()
import shoe_fb
# baskets : `design/art/concepts/wpn_demain_9_sneakers_v1.png` (semelle épaisse à étages, empeigne crème sur maille noire, virgules jaune-vert, col chaussette noir)
SNK = dict(len=0.300, heel_back=0.064, width=0.128, sole=0.040, sole_w=1.12, drop=0.35, collar=0.13, spring=0.014, cream=[0.70, 0.66, 0.58], lime=[0.62, 0.66, 0.26], cheville=0.031)
for sd, nm in (("r", "jambe_d"), ("l", "jambe_g")):
    leg = [p for p in h.parts if p["name"] == nm][0]; c0 = leg["C"][-1]
    shoe_fb.build(h, sd, "RightFoot" if sd == "r" else "LeftFoot", (c0[0], c0[2] + 0.005), "sneaker", SNK, name="basket")
h.write_manifest(dict(materials={"plaques": plaques, "basket_dessus": {"albedo": "basket_dessus.png", "rough": 0.6, "spec": 0.3}, "basket_semelle": {"albedo": "basket_semelle.png", "rough": 0.55, "spec": 0.3}, "tete": dict(albedo="tete.png", rough=0.5, spec=0.35, sss=0.12),
    "meches": cheveux,
    "coque": {"albedo": "coque.png", "normal": "coque_n.png", "normal_strength": 0.8, "rough": 0.55, "spec": 0.35},
    "holo": {"albedo": "holo.png", "emission": "holo.png", "emit": 0.35, "alpha": 0.55, "rough": 0.15, "spec": 0.8},
    "cristal": {"color": [0.80, 0.84, 0.90], "emit_color": [0.55, 0.65, 0.85], "emit": 0.25, "alpha": 0.5, "rough": 0.08, "spec": 0.9}}))
