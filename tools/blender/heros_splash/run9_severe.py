import os, sys, math, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from heroes_fb import Hero, UP, REP, sstep
from cloth_fb import sheet, height_weights, velvet_cape
from PIL import Image
R_ = "(mx>0.55)&(sat<0.32)&(r>=b)"
G_ = "(mx>0.40)&(sat<0.45)&(r>=b)"
# os_x : épaules, coudes et poignets du squelette ramenés sur le dessin (longueurs de la vue bras baissés de la planche)
cfg = dict(plaques_res=1, body_ref=UP + "design/art/trellis/severe_tpose_face.png", body_tw=1024, image=UP + "design/art/concepts/chr_severe_poses_v1.png", rig="severe", mesh="Severe", os_x={"LeftArm": 0.207, "LeftForeArm": 0.467, "LeftHand": 0.712, "RightArm": -0.207, "RightForeArm": -0.467, "RightHand": -0.712}, axis=311, feet=660, top=45, height=1.955, back_axis=880,
    head=dict(neck_rz=0.05, side_smooth=6, mouth_smooth=dict(r=0.016, n=10), ear_tune=dict(k=1.08, flare=1.2, fade=0.016), targets={"caucasian-female-young": 1.0, "universal-female-young-averagemuscle-minweight": 0.6, "head-oval": 0.3}, eyeL=(322, 67.4), eyeR=(300.4, 67), chin=95, bald=True, cut=0.8,
        ref=dict(path=UP + "design/art/trellis/severe_tpose_face.png", eyeL=(591.0, 82.6), eyeR=(552.8, 82.8), lm=REP + "severe.json", mh=REP + "mh_severe.npz",
                 pose=(-12, 0, 0), aniso=True, anchor_gap=0.03, front_z0=-0.03, front_fade=0.07, nose=0, mouth=0, chin=135, ears=(95, 127, 520, 623), fit_ears=False),
        face=dict(delight=0.6, iris_follow=0.6, skin=[0.62, 0.42, 0.33], warm=[1.0, 1.0, 1.0], blush=0.0, detail=0.0, eyes_paint=False, iris=[0.36, 0.38, 0.36],
                  proj_alpha=1.0, proj_oval=(0.12, 0.16, 0.15), proj_tone=0.0, proj_fz=0.35, lid=-0.12, lash=0.04, back_fill=[0.78, 0.55, 0.46], back_fill_down=0.13, front_min=0.05),
        inpaint=[([[196,0],[268,0],[268,140],[196,140]], 0.6), ([[880,0],[950,0],[950,140],[880,140]], 0.6)]),
    hands=dict(wrist_r=(104, 158), tip_r=30, wrist_l=(518, 158), tip_l=583), glow=0.0,
    relief=[dict(rule=R_, amount=0.002)])
h = Hero(cfg, sys.argv[1]); J = h.Jpx
c_ = h.A[150:166, 100:200].reshape(-1, 3); sat_ = (c_.max(1) - c_.min(1)) / np.maximum(c_.max(1), 1e-4); skin = np.median(c_[sat_ > 0.12], 0); print("peau", (skin * 255).round()); h.tile("peau", skin)
h.loft_y("torse", [[297,116],[325,116],[332,124],[352,134],[388,145],[390,170],[366,185],[362,230],[352,262],[358,300],[262,300],[268,262],[258,230],[254,185],[232,170],[232,145],[270,134],[290,124]],
         2.6, [[116,0.8],[128,0.66],[150,0.52],[200,0.62],[260,0.66],[300,0.7]], ["Hips","Spine","Spine2","Neck"], J["Head"], k=64, use_fg=False)
h.loft_x("bras_d", [[236,138],[236,180],[84,172],[84,145]], 86, -1, 0.92, ["RightShoulder","RightArm","RightForeArm","RightHand"], (30,158))
h.loft_x("bras_g", [[386,138],[386,180],[540,172],[540,145]], 538, 1, 0.92, ["LeftShoulder","LeftArm","LeftForeArm","LeftHand"], (583,158))
for nm, poly in (("jambe_d", [[262,300],[310,300],[306,400],[298,500],[296,600],[298,622],[246,622],[250,600],[244,500],[246,400]]),
                 ("jambe_g", [[312,300],[358,300],[376,400],[378,500],[375,600],[378,622],[324,622],[326,600],[322,500],[316,400]])):
    h.loft_y(nm, poly, 2.4, 0.85, ["Hips","Robe1","Robe2"], (h.AX, 622), k=48, use_fg=False)
# Sévère n'a pas d'os de jambe (elle flotte, deux os de robe) : les jambes du corps sont placées d'après le dessin et suivent la robe
_zh = -h.Jy["Hips"]; _jb = {}
for _g, _s in (("Left", 1.0), ("Right", -1.0)): _jb.update({_g + "UpLeg": (_s * 0.10, 0.975, _zh), _g + "Leg": (_s * 0.150, 0.527, _zh), _g + "Foot": (_s * 0.160, 0.12, _zh)})
# Bras nus : corps sec et musclé (le dessin montre des bras nerveux), texture peu déroulée (le modelé peint reste en place),
# avant-bras qui suit en partie la main (la paume tournée vers le ciel ne vrille plus la peau), poignet prolongé dans la main.
h.build_body_mh(cibles={"caucasian-female-young": 1.0, "universal-female-young-maxmuscle-minweight": 1.3, "universal-female-young-maxmuscle-averageweight": 0.5},
                articulations=_jb, jambes_sur=("Robe1", "Robe2"), bornes_tronc=(1.0, 1.3), k_tronc=1.0, bornes_jambes=(0.9, 1.5),
                reperes=dict(bras=dict(L=(376, 452, 518), R=(246, 170, 104))), deroule=0.35, torsion=0.45, poignet=0.8, relief_bras=0.12, bras_dessin=True, fondu_main="peau",
                teinte_jambes=dict(haut=skin * 0.40, bas=[0.66, 0.58, 0.47], genou=0.56))      # jambes cachées par la robe sur le dessin : peau dans l'ombre, ivoire sous le genou (jambières, bottines)
if os.environ.get("BS_CORPS_SEUL"): h.write_manifest(); sys.exit(0)
h.make_head()
h.make_hands({1:(3,5,4), 2:(2,4,3), 3:(2,4,3), 4:(3,5,4), 5:(4,6,5)}, tiles={"main": "peau"}, hs=1.0)
# ---- épines : deux cornes noires articulées derrière l'épaule droite (segments droits, nœuds aux coudes, comme sur la planche)
V = []; F = []
def corne(pts, rayons, sides=6, noeud=1.35):
    """Corne faite de segments droits : pts = polyligne, rayons = rayon à chaque point. Un renflement à chaque coude."""
    pts = [np.asarray(q, float) for q in pts]; an = []
    for i in range(len(pts) - 1):
        a_, b_ = pts[i], pts[i + 1]; ra, rb = rayons[i], rayons[i + 1]
        for s_, k_ in ((0.0, noeud if i else 1.15), (0.10, 1.0), (0.90, 1.0)): an.append((a_ + (b_ - a_) * s_, (ra + (rb - ra) * s_) * k_))
    an.append((pts[-1], 0.002))
    base = len(V); ref = np.array([0.3, 0.0, 1.0])
    for i, (q, r) in enumerate(an):
        d = an[min(i + 1, len(an) - 1)][0] - an[max(i - 1, 0)][0]; d /= np.linalg.norm(d)
        u = np.cross(d, ref); u /= np.linalg.norm(u); w = np.cross(d, u)
        for k in range(sides): th = 2 * math.pi * (k + 0.5 * (i % 2 == 0 and 0)) / sides; V.append(q + r * (math.cos(th) * u + math.sin(th) * w))
    for i in range(len(an) - 1):
        for k in range(sides): F.append([base + i * sides + k, base + i * sides + (k + 1) % sides, base + (i + 1) * sides + (k + 1) % sides, base + (i + 1) * sides + k])
X, Y = h.X, h.Y
_allP = np.concatenate([p["P"].reshape(-1, 3) for p in h.parts if p["name"] in ("torse", "bras_d")]); _cz = h.parts[0]["C"][:, 2].mean()
def anchor(px, inset=0.012):      # racine posée sur le dessus de l'épaule, côté dos (fixée à la tenue, pas en l'air)
    sel = (np.abs(_allP[:, 0] - X(px)) < 0.012) & (_allP[:, 2] < _cz - 0.01); q = _allP[sel][np.argmax(_allP[sel][:, 1])]
    return q + np.array([0, -inset - 0.02, inset])
r1 = anchor(246); r2 = anchor(262); print("épines : racines", np.round(r1, 3), np.round(r2, 3))
# points relevés sur la planche (vue bras baissés) : écart à l'axe (m), hauteur (m)
corne([r1, [-0.29, 1.765, r1[2] - 0.035], [-0.295, 1.86, r1[2] - 0.045], [-0.31, 1.955, r1[2] - 0.04]], [0.026, 0.019, 0.014, 0.005])
corne([r2, [-0.21, 1.796, r2[2] - 0.03], [-0.19, 1.884, r2[2] - 0.04], [-0.237, 2.019, r2[2] - 0.03]], [0.026, 0.019, 0.014, 0.005])
V = np.array(V); F = np.array(F)
h.add_piece("epines", V, F, np.zeros((len(F), 4, 2), np.float32), h.wone(len(V), "Spine2"), "noir", smooth=False, extra=dict(attache="Spine2", objet="Epines"))
# ---- cape : velours rouge simulé, ouverte devant (le buste drapé reste visible), fente qui découvre les jambières
tor = h.parts[0]
def ring_ab(y):
    i = int(np.argmin(np.abs(tor["ctr"][:, 1] - y))); ring = tor["P"][i]
    return tor["C"][i, 0], tor["C"][i, 2], (ring[:, 0].max() - ring[:, 0].min()) / 2, (ring[:, 2].max() - ring[:, 2].min()) / 2
fgw = {}
for y in range(170, 656, 2):
    xs = np.where(h.fg[y, 40:600])[0] + 40; fgw[y] = ((xs[-1] - xs[0]) / 2 * h.S) if len(xs) else 0.2
# Silhouette relevée sur la planche (demi-largeur par hauteur, px de planche -> m). Devant, les pans tombent droit ; le dos
# s'évase davantage et porte la traîne. Avant : la cape suivait un cône, 20 à 35 % trop large en bas, pans avant projetés vers l'avant.
CY = [170, 200, 260, 300, 340, 400, 460, 520, 580, 620, 640, 655, 662]
CA = [0.20, 0.25, 0.270, 0.280, 0.295, 0.320, 0.360, 0.405, 0.460, 0.520, 0.585, 0.655, 0.69]
CBD = [0.13, 0.15, 0.19, 0.22, 0.24, 0.27, 0.31, 0.36, 0.42, 0.49, 0.56, 0.63, 0.67]
CBF = [0.11, 0.12, 0.13, 0.14, 0.15, 0.17, 0.19, 0.22, 0.25, 0.29, 0.33, 0.37, 0.39]
gy = [140, 200, 290, 330, 400, 500, 660]; gv = [150, 124, 100, 46, 56, 52, 38]
rng = np.random.default_rng(4); folds_ph = rng.uniform(0, 6.28, 4)
def cape_pt(t, c):
    """Cape sans simulation : plis qui se creusent vers le bas, bords avant plaqués au buste puis tombant droit, traîne dans le dos."""
    g0 = math.radians(150); phi0 = math.pi / 2 + g0 / 2 + (2 * math.pi - g0) * c; back = max(0.0, -math.sin(phi0))
    ypin = 170 - 34 * back ** 1.5
    yend = 662 + 60 * back ** 2.2                       # traîne : plus longue dans le dos
    y = ypin + (yend - ypin) * t; yc = min(y, 658)
    g = math.radians(np.interp(yc, gy, gv)); phi = math.pi / 2 + g / 2 + (2 * math.pi - g) * c
    cx, cz, at_, bt_ = ring_ab(min(yc, 296))
    a = max(float(np.interp(yc, CY, CA)), at_ + 0.015) / 1.06
    b = float(np.interp(yc, CY, CBD if math.sin(phi) < 0 else CBF)); b = max(b, bt_ + 0.02)
    # bords avant plaqués au buste jusqu'à la hanche : on ne voit plus l'intérieur de la cape à côté du torse
    e_ = (1 - sstep(min(c, 1 - c) / 0.16)) * (1 - sstep((yc - 285) / 50))
    a = a + (at_ + 0.012 - a) * e_; b = b + (bt_ + 0.016 - b) * e_
    A1 = 0.07 * sstep((yc - 230) / 320); A2 = 0.03 * sstep((yc - 200) / 220)
    edge = max(0.0, 1 - min(c, 1 - c) / 0.07) * sstep((yc - 300) / 120)
    f = 1 + A1 * math.sin(phi * 7 + folds_ph[0]) + A2 * math.sin(phi * 15 + folds_ph[1]) + 0.045 * edge * math.sin(h.Y(yc) * 30 + folds_ph[2])
    p = np.array([cx + a * f * math.cos(phi), h.Y(y), cz + b * f * math.sin(phi)])
    if p[1] < 0.006:                                    # au sol : le tissu se couche et s'étale vers l'extérieur
        ex = 0.006 - p[1]; d = np.array([p[0] - cx, 0, p[2] - cz]); d /= np.linalg.norm(d) + 1e-9; p = p + d * ex * 0.9; p[1] = 0.006 + 0.004 * math.sin(phi * 9 + folds_ph[3]) * min(1, ex / 0.05)
    return p
JY = {b: v["head"][2] for b, v in h.rig["bones"].items()}
RW, CW = 80, 112
Vc = np.array([cape_pt(r / RW, cc / CW) for r in range(RW + 1) for cc in range(CW + 1)])
idx = lambda r, cc: r * (CW + 1) + cc
Fc = np.array([[idx(r, cc), idx(r, cc + 1), idx(r + 1, cc + 1), idx(r + 1, cc)] for r in range(RW) for cc in range(CW)])
UVg = np.array([[cc / CW, 1 - r / RW] for r in range(RW + 1) for cc in range(CW + 1)], np.float32)
Wc = height_weights(h, [("Spine2", JY["Spine2"]), ("Spine", JY["Spine"]), ("Hips", JY["Hips"]), ("Robe1", JY["Robe1"]), ("Robe2", JY["Robe2"]), ("Robe2", 0.0)])(Vc)
h.add_piece("cape", Vc, Fc, UVg[Fc], Wc, "cape", smooth=True)
from cloth_fb import velvet_cape2
velvet_cape2(h.out + "/cape.png", eclat=1.3, plis=0.2, galons_dos=(0.36, 0.64))
h.collar(140, 107, (0.080, 0.072), (0.076, 0.066), (0, 9), [0.80, 0.72, 0.60], piping=[0.62, 0.52, 0.40], thick=0.008, zoff=0.02, flare=0.010, noise=0.015, proj=True)
import plates_fb
pk = plates_fb.PlateKit(h)
pk.plate("plastron", "torse", [[260,112],[386,112],[392,182],[256,182]], rule=R_, gap=0.004, thick=0.014, bevel=0.012, os="Spine2")
pk.plate("epaule_tg", "torse", [[326,124],[392,124],[392,172],[326,172]], rule=R_, gap=0.018, thick=0.012, bevel=0.012, up=-0.3, os="Spine2")
pk.plate("jambiere_d", "jambe_d", [[232,402],[304,402],[304,656],[232,656]], rule=G_, gap=0.006, thick=0.012, bevel=0.012, close=6, os="Robe2")
pk.plate("jambiere_g", "jambe_g", [[316,402],[394,402],[394,656],[316,656]], rule=G_, gap=0.006, thick=0.012, bevel=0.012, close=6, os="Robe2")
plaques = pk.bake()
import shoe_fb
PB = dict(len=0.30, heel_back=0.055, width=0.108, sole=0.014, collar=0.17, spring=0.016, ivory=[0.74, 0.66, 0.54], sole_w=1.04,
          pitch=34, yaw=8, pivot=0.115, garde=(0.046, 0.066, 0.20, 0.105))      # elle flotte : pieds pendants, pointe vers le sol, comme sur la planche      # solerets : pointus, plus larges que le pied nu, col haut qui rejoint la jambière
for sd, nm in (("r", "jambe_d"), ("l", "jambe_g")):
    leg = [p for p in h.parts if p["name"] == nm][0]; c0 = leg["C"][-1]
    shoe_fb.build(h, sd, "Robe2", (c0[0], c0[2] + 0.004), "pointed", PB, name="bottine")
h.write_manifest(dict(materials={"plaques": plaques, "bottine_dessus": {"albedo": "bottine_dessus.png", "rough": 0.45, "spec": 0.4}, "bottine_semelle": {"albedo": "bottine_semelle.png", "rough": 0.6, "spec": 0.3}, "tete": dict(albedo="tete.png", rough=0.5, spec=0.35, sss=0.12),
    "noir": {"color": [0.025, 0.022, 0.028], "rough": 0.32, "spec": 0.6}, "cape": {"albedo": "cape.png", "emission": None, "rough": 0.8, "spec": 0.2}}))
