"""Le Fantassin refait de zéro sur la chaîne heros_splash (corps MakeHuman habillé), d'après la planche face/dos
`design/art/concepts/chr_fantassin_turnaround_face_dos.png` et le splash art `design/art/f4-le-deserteur-v3-corruption.png`.
    python3 run9_fantassin.py <dossier de sortie>
Squelette Mixamo du jeu (`Fantassin_Rig`, os `mixamorig:*`) : rigs.json garde les noms sans préfixe, `prefixe_os` le remet."""
import os, sys, math, json, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from heroes_fb import Hero, UP, REP, RIGS, sstep
from build_hero import poly_mask, save
from PIL import Image
import nettoyer_planche_fantassin as npf
PLANCHE = UP + "design/art/concepts/chr_fantassin_turnaround_face_dos.png"
os.makedirs(sys.argv[1], exist_ok=True); NETTE = os.path.join(sys.argv[1], "planche_nettoyee.png")
Image.fromarray((npf.nettoyer(PLANCHE) * 255).astype(np.uint8)).save(NETTE)      # planche sans lames, épaulière ni cape : elles sont modélisées à part
TETE = {"caucasian-male-young": 1.0, "universal-male-young-averagemuscle-averageweight": 0.7}      # mêmes cibles que reperes/mh_fantassin.npz
CIBLES = {"caucasian-male-young": 1.0, "universal-male-young-maxmuscle-averageweight": 0.75}
# Échelle : les épaules du squelette (1,374 m) tombent sur l'axe des bras du dessin (y = 187 px), pieds à 766 px.
VR = json.load(open(REP + "fantassin_ref.json"))
S_ = 1.374 / (766 - 187); TOP = 22
cfg = dict(plaques_res=1, hors_recalage=("tete", "yeux", "cheveux_coque", "meches", "cheveux", "col", "col2", "col_int", "nuque"), image=NETTE, rig="fantassin", mesh="Fantassin", axis=444, feet=766, top=TOP, height=S_ * (766 - TOP), back_axis=1231,
    head=dict(neck_rz=0.05, side_smooth=6, mouth_smooth=dict(r=0.014, n=10), targets=dict(TETE), eyeL=tuple(VR["planche"]["eyeL"]), eyeR=tuple(VR["planche"]["eyeR"]), chin=VR["chin_planche"], cut=1.1, neck_r=0.06,
        # visage : la tête de face de la planche, redressée et agrandie (reperes/prep_fantassin.py)
        ref=dict(path=REP + "fantassin_ref.png", eyeL=tuple(VR["eyeL"]), eyeR=tuple(VR["eyeR"]), lm=REP + "fantassin.json", mh=REP + "mh_fantassin.npz", hair_rule="(lum < 0.34) & (sat > 0.12) & (sat < 0.62)",
                 aniso=True, pose_limit=(15, 8, 4), anchor_gap=0.04, front_z0=-0.04, front_fade=0.06, nose=VR["nose"], mouth=VR["mouth"], chin=VR["chin"]),
        face=dict(delight=0.6, iris_follow=0.6, skin=[0.60, 0.44, 0.38], warm=[1.0, 1.0, 1.0], blush=0.0, detail=0.0, eyes_paint=False, iris=[0.30, 0.20, 0.12],
                  proj_alpha=1.0, proj_oval=(0.12, 0.16, 0.15), proj_tone=0.0, proj_fz=0.35, jaw_cut=True, front_min=0.0, back_fill='auto', back_fill_down=0.30, lid=0.24, lash=0.05, iris_r=0.47, sclera=(0.80, 0.76, 0.72))), hands=dict(wrist_r=(143, 187), tip_r=47, wrist_l=(745, 187), tip_l=810), glow=0.0)
h = Hero(cfg, sys.argv[1]); J = h.Jpx
print("articulations (px) :", {k: (round(v[0]), round(v[1])) for k, v in J.items() if k in ("Hips", "Spine2", "Neck", "Head", "LeftArm", "LeftForeArm", "LeftHand", "RightArm", "RightHand", "LeftUpLeg", "LeftLeg", "LeftFoot")})
from scipy import ndimage as ndi
from build_hero import fill_bg
# Le dessin a un liseré clair sur tout son contour (lumière de dos) : étalé sur les flancs il donnait des bandes grises.
# La couleur hors silhouette est prise 9 px à l'intérieur du trait.
h.Ac = fill_bg(h.A, ndi.binary_erosion(h.fg, iterations=9))
c_ = h.A[176:198, 640:690].reshape(-1, 3); skin = np.median(c_, 0); print("peau", (skin * 255).round()); h.tile("peau", skin)
h.loft_y("torse", [[430,122],[458,122],[472,130],[503,146],[512,160],[516,205],[518,220],[510,240],[514,260],[516,285],[519,360],[524,400],[364,400],[369,360],[372,285],[374,260],[378,240],[370,220],[372,205],[376,160],[385,146],[416,130]],
         2.6, [[122,0.80],[132,0.70],[160,0.56],[220,0.62],[285,0.66],[400,0.72]], ["Hips","Spine","Spine1","Spine2","Neck"], J["Head"], k=64, use_fg=False)
h.loft_x("bras_d", [[378,156],[378,216],[143,216],[143,160]], 143, -1, 0.95, ["RightShoulder","RightArm","RightForeArm","RightHand"], (47,187))
h.loft_x("bras_g", [[510,156],[510,216],[745,216],[745,160]], 745, 1, 0.95, ["LeftShoulder","LeftArm","LeftForeArm","LeftHand"], (810,187))
_rt = [[400,0.95],[470,0.95],[550,0.92],[650,1.0],[705,1.0]]
h.loft_y("jambe_d", [[364,400],[442,400],[440,470],[435,550],[425,650],[421,705],[371,705],[362,650],[360,550],[366,470]], 2.4, _rt, ["RightUpLeg","RightLeg","RightFoot"], (J["RightFoot"][0], 705), k=48, use_fg=False, sm=3)
h.loft_y("jambe_g", [[446,400],[524,400],[526,470],[535,550],[523,650],[519,705],[470,705],[465,650],[454,550],[448,470]], 2.4, _rt, ["LeftUpLeg","LeftLeg","LeftFoot"], (J["LeftFoot"][0], 705), k=48, use_fg=False, sm=3)
h.build_body_mh(cibles=CIBLES, reperes=dict(cheville=705, genou=546, entrejambe=400), ligne_epaule=True, bras_dessin=True, relief_bras=0.10, jambes_dessin=True, relief_jambes=0.10, bornes_tronc=(0.75, 2.0), bornes_jambes=(0.6, 2.6))
def finir(extra=None):
    h.write_manifest(extra); p = os.path.join(h.out, "pieces.json"); man = json.load(open(p)); pre = RIGS["fantassin"]["prefixe_os"]
    man["prefixe_os"] = pre; man["bones"] = [pre + b for b in man["bones"]]
    if man.get("liaison"): man["liaison"] = {pre + b: m for b, m in man["liaison"].items()}
    for q in man["pieces"]:
        if q.get("attache"): q["attache"] = pre + q["attache"]
    json.dump(man, open(p, "w"), indent=1)
if os.environ.get("BS_CORPS_SEUL"): finir(); sys.exit(0)
h.make_head()
# Nuque : le cou de la tête est coupé derrière (neck_rz) et le cou du corps s'arrête à l'os de la tête, plus bas que la tête du
# dessin. Un demi-anneau de peau ferme l'arrière du cou, sous les cheveux.
h.collar(156, 108, (0.058, 0.060), (0.047, 0.052), (95, 95), list(skin * 0.82), piping=None, thick=0.004, zoff=0.040, flare=0.0, noise=0.0, name="nuque", K=32, R=7)
if os.environ.get("BS_SANS_CHEVEUX"): finir(dict(materials={"tete": dict(albedo="tete.png", rough=0.5, spec=0.35, sss=0.12)})); sys.exit(0)
# ---- cheveux : bruns, en mèches décoiffées (splash art) ; coque posée sur le crâne puis mèches
import face_fb, hair_fb
LIGNE = [(0, ("eye", 6.4)), (25, ("eye", 6.2)), (50, ("eye", 4.6)), (70, ("eye", 1.2)), (90, ("eye", -1.6)), (120, ("eye", -4.0)), (150, ("eye", -6.2)), (180, ("eye", -7.2))]
h.hair_taper = 0.02
h.hair_shell(LIGNE, dict(front=0.3, back=0.7, min=0.004, max=0.010, max_top=0.014), curl=0.005, curl_freq=(160, 260, 400), subdiv=2, mat="coque", mat_uv="proj", hair_gain=0.75,
             proj_rule="(lum < 0.34) & (sat > 0.12) & (sat < 0.62)")
pal = hair_fb.palette_ref(h, n=8); print("teintes cheveux", [list((np.array(p) * 255).round()) for p in pal])
cheveux = hair_fb.grow(h, dict(n=1500, overrun=0.03, seed=5, tone=1.0, whorl_gap=0.010, max_rise=0.015, hairline_eye=[(a, v[1]) for a, v in LIGNE],
                               cols=pal, whorl=[0.0, 0.12, -0.05], sweep=[-0.6, -0.25, 0.0], max_z=0.062, face_top=0.045, gravity=0.22, away=1.1,
                               length=(0.06, 0.15), width=0.018, step=0.007, noise=0.10, smooth=3.0, flick=0.02, layer_min=0.45, rise=2.0, vol_back=0.7, vol_front=0.45, vol_max=0.10, base_off=0.010,
                               wisp=0.3, front_up=0.9, front_z=0.02, front_maxy=0.10, use_ref=True, ref_max_y=405, max_py_back=128))
MATS = {"tete": dict(albedo="tete.png", rough=0.5, spec=0.35, sss=0.12), "meches": cheveux, "coque": {"albedo": "coque.png", "normal": "coque_n.png", "normal_strength": 0.8, "rough": 0.55, "spec": 0.35}}
# ---- mains : peau nue (la droite tient l'épée, la gauche est détendue)
_poing = {1: (18, 30, 30), 2: (62, 86, 58), 3: (64, 88, 60), 4: (66, 90, 60), 5: (68, 90, 62)}
# Main gauche ouverte et relâchée comme sur le splash art : doigts à peine repliés, de plus en plus vers l'auriculaire. Fermée en
# demi-poing (v10-v11) elle faisait une boule sans forme. Mains un peu plus fines que celles de MakeHuman (doigts longs du dessin).
_detendue = {1: (8, 14, 10), 2: (16, 30, 18), 3: (22, 36, 22), 4: (28, 42, 24), 5: (34, 46, 26)}
h.make_hands({"r": _poing, "l": _detendue}, tiles={"main": "peau", "tip": "peau"}, hs=float(os.environ.get("BS_MAIN", "0.88")), mince=(0.90, 0.92))
# ---- prise de l'épée : la poignée passe dans le creux du poing droit, parallèle à la ligne des phalanges, la garde juste
# au-dessus de l'index. Écrite dans pieces.json (repère Blender, bras en croix) ; assemble_fb.py y pose l'objet `Epee`.
_d = h.mains["r"]["doigts"][1:]; _c = _d.mean(1); _u = _c[0] - _c[3]; _u /= np.linalg.norm(_u); _m = _c.mean(0); _toB = lambda p: [float(p[0]), float(-p[2]), float(p[1])]
PRISE = {"Epee": dict(origine=_toB(_m + _u * ((_c[0] - _m) @ _u + float(os.environ.get("BS_GARDE", "0.040")))), axe=_toB(_u))}
print("prise : creux du poing", _m.round(3), "axe", _u.round(3), "| doigts à", np.linalg.norm(_d - (_m + np.outer((_d.reshape(-1, 3) - _m) @ _u, _u)).reshape(_d.shape), axis=2).round(3).tolist())
if os.environ.get("BS_SANS_PIECES"): finir(dict(materials=MATS)); sys.exit(0)
# ---- habits en relief, épaulière de pierre, cape en lambeaux, bottes : pieces_fantassin.py (dessinés bras baissés, sur le corps écrit)
finir(dict(materials=MATS, garder=["Epee", "Lames"], repos_du_squelette=True, prise=PRISE, remplacer=({"Epee": os.environ["BS_EPEE"]} if os.environ.get("BS_EPEE") else {})))
import pieces_fantassin as pf
pf.habiller(sys.argv[1])
