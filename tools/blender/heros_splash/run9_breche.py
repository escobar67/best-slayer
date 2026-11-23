import os, sys, numpy as np; sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from heroes_fb import Hero, UP, REP
cfg = dict(plaques_res=1, body_ref=UP + "design/art/trellis/breche_tpose_face.png", body_tw=1024, image=UP + "design/art/concepts/chr_breche_temporel_poses_v1.png", rig="breche", mesh="Breche", axis=309, feet=630, top=37, height=1.906, back_axis=880,
    head=dict(neck_rz=0.05, side_smooth=6, ear_tune=dict(k=1.15, flare=1.35, fade=0.016), targets={"african-male-old": 1.0}, eyeL=(323, 68.4), eyeR=(299.6, 68), chin=100, cut=1.1, neck_r=0.06,
        ref=dict(hair_rule="(lum > 0.45) & (sat < 0.25)", path=UP + "design/art/trellis/breche_tpose_face.png", eyeL=(533.5, 219.5), eyeR=(492.7, 219.2), lm=REP + 'breche.json', mh=REP + 'mh_breche.npz', pose=(-15, 0, 0), aniso=True, anchor_gap=0.03, front_z0=-0.03, front_fade=0.07, nose=236, mouth=254, chin=281.7, ears=(233, 272, 454, 571), fit_ears=False),
        crown_box=(296, 40, 324, 50),
        face=dict(delight=0.7, iris_follow=0.6, skin=[0.52, 0.34, 0.24], warm=[1.0, 1.0, 1.0], blush=0.0, detail=0.0, eyes_paint=False, iris=[0.30, 0.20, 0.12], lid=0.15, lash=0.045, iris_r=0.44, sclera=(0.78, 0.72, 0.66),
                  proj_alpha=1.0, proj_oval=(0.12, 0.13, 0.15), proj_tone=0.0, proj_fz=0.35, neck_clean=dict(depth=1.4), front_min=0.05, back_fill='auto', back_fill_down=0.30, fuzz=dict(hairline=[(0, 6.6), (20, 6.5), (40, 5.6), (55, 3.4), (70, -0.6), (90, -2.4), (110, -3.4), (140, -5.5), (180, -6.8)], col=[0.62, 0.60, 0.57], below=0.010, amt=0.75),
                  )),
    body_gain=0.82, repaint=[([[290,113],[328,113],[341,146],[277,146]], [0.15, 0.19, 0.28])], no_skin=['torse', 'bras_d', 'bras_g', 'jambe_d', 'jambe_g'], hands=dict(wrist_r=(100, 152), tip_r=30, wrist_l=(518, 152), tip_l=588), glow=0.0,
    relief=[dict(rule="(mx>0.5)&(sat<0.3)&(r>=b-0.02)", amount=0.002)])
h = Hero(cfg, sys.argv[1]); J = h.Jpx
c_ = h.A[140:165, 525:585].reshape(-1, 3); sat_ = (c_.max(1) - c_.min(1)) / np.maximum(c_.max(1), 1e-4); skin = np.median(c_[sat_ > 0.2], 0); print("peau", (skin * 255).round()); h.tile("peau", skin)
h.loft_y("torse", [[288,118],[330,118],[340,122],[390,128],[392,175],[385,235],[378,250],[398,262],[402,335],[372,345],[309,352],[246,345],[218,335],[222,262],[240,250],[233,235],[226,175],[228,128],[278,122]],
         2.6, [[118,0.8],[122,0.62],[140,0.56],[200,0.66],[245,0.72],[270,0.64],[340,0.6]], ["Hips","Spine","Spine2","Neck"], J["Head"], k=64)
h.loft_x("bras_d", [[234,108],[234,196],[98,196],[98,108]], 100, -1, 0.95, ["RightArm","RightForeArm","RightHand"], (30,152))
h.loft_x("bras_g", [[384,108],[384,196],[520,196],[520,108]], 518, 1, 0.95, ["LeftArm","LeftForeArm","LeftHand"], (588,152))
h.loft_y("jambe_d", [[205,342],[307,350],[307,590],[205,590]], 2.4, 0.9, ["RightUpLeg","RightLeg","RightFoot"], (J["RightFoot"][0], 590), k=48)
h.loft_y("jambe_g", [[311,350],[413,342],[413,590],[311,590]], 2.4, 0.9, ["LeftUpLeg","LeftLeg","LeftFoot"], (J["LeftFoot"][0], 590), k=48)
h.build_body_mh(cibles={"african-male-old": 0.6, "caucasian-male-old": 0.4, "universal-male-old-maxmuscle-averageweight": 0.5, "universal-male-old-averagemuscle-maxweight": 0.3},
                reperes=dict(entrejambe=372), bornes_tronc=(0.95, 1.45), k_tronc=0.85)
if os.environ.get("BS_CORPS_SEUL"): h.write_manifest(); sys.exit(0)
h.make_head()
import face_fb
_hm = h.A[40:78, 285:335].reshape(-1, 3); _hm = _hm[(_hm.max(1) > 0.55) & ((_hm.max(1) - _hm.min(1)) / np.maximum(_hm.max(1), 1e-4) < 0.15)]
print("couleur cheveux du dessin", (np.median(_hm, 0) * 255).round())
face_fb.hair_set(h.out, np.percentile(_hm, 60, 0) * 0.88, roots=0.45, strength=3.0, wave=7, contrast=0.24)
from PIL import Image as _I
for _n in ("cheveux.png", "cheveux_n.png"):      # racines côté implantation (v = 0), pas au sommet
    _im = _I.open(h.out + "/" + _n); _im.transpose(_I.FLIP_TOP_BOTTOM).save(h.out + "/" + _n)
Yp = h.Y
h.hair_taper = 0.025; h.hair_ear_gap = 0.012; h.hair_taper_side = 0.04; h.hair_taper_front = 0.03; h.hair_clamp = True
h.hair_shell([(0, ("eye", 6.6)), (20, ("eye", 6.5)), (40, ("eye", 5.6)), (55, ("eye", 3.4)), (70, ("eye", -0.6)), (90, ("eye", -2.4)), (110, ("eye", -3.4)), (140, ("eye", -5.5)), (180, ("eye", -6.8))], (0.010, 0.0035, 0.004), curl=0.0, grooves=None, subdiv=2, mat="cheveux", mat_uv="locks", locks=dict(period=0.024, amp=0.0030, amp2=0.0008, wave=0.009, wavelen=0.05, jit=0.008, clump=0.0022, t0=0.55, t1=0.30, st=0.06, lo=0.12, light=[0.86, 0.84, 0.81], dark=[0.30, 0.28, 0.27]))
import hair_fb
pal = hair_fb.palette(h, (280, 35, 345, 100), n=8); pal = [p for p in pal if np.mean(p) > 0.35] or pal
print("teintes cheveux", [list((np.array(p) * 255).round()) for p in pal])
meches = hair_fb.grow(h, dict(n=0, seed=5, tone=0.95, hairline_px=[49, 55, 77, 93, 95], cols=pal, whorl=[0.0, 0.09, -0.08], whorl_gap=0.015,
                              sweep=[0, 0, 0], gravity=0.35, away=0.9, length=(0.015, 0.035), width=0.007, step=0.004, noise=0.25, smooth=1.2, flick=0.006,
                              layer_min=0.6, rise=4.0, vol_back=0.5, vol_front=0.2, vol_max=0.03, front_up=1.2, front_z=0.04, front_maxy=0.06, max_rise=0.02,
                              hair_rule='(lum > 0.36) & (sat < 0.28)', max_py=100, max_py_back=104, tex_curl=0.6, min_pts=3, spec=0.25))
h.make_hands({1:(3,5,4), 2:(3,6,4), 3:(3,6,4), 4:(4,7,5), 5:(5,8,6)}, tiles={"main": "peau"})
h.collar(134, 117, (0.064, 0.062), (0.060, 0.058), (0, 0), [0.11, 0.15, 0.23], piping=None, thick=0.004, zoff=0.014, flare=0.0, noise=0.04, name="col_int")      # encolure ronde du sous-vêtement (cache le bas du cou)
h.collar(150, 104, (0.082, 0.078), (0.086, 0.076), (4, 62), [0.12, 0.16, 0.25], piping=[0.80, 0.70, 0.52], thick=0.007, zoff=0.020, flare=0.016, proj=False, edge_piping=True, back_rise=0.03)
import plates_fb
pk = plates_fb.PlateKit(h)
pk.plate("cuirasse", "torse", [[238,138],[380,138],[384,244],[234,244]], gap=0.006, thick=0.013, bevel=0.016, smooth=3.0, os="Spine2")
# Chaque plaque suit un seul os : épaulières et sangles fixées au buste (penchées vers le bras, comme sur les vues bras baissés),
# brassards sur l'avant-bras, tassettes sur la cuisse, jambières sur le tibia.
for sd_, G_, part, cap, strap in (("d", "Right", "bras_d", [[192,110],[262,110],[262,168],[192,168]], [[248,108],[286,108],[286,180],[248,180]]),
                                  ("g", "Left", "bras_g", [[356,110],[426,110],[426,168],[356,168]], [[332,108],[370,108],[370,180],[332,180]])):
    pk.plate("epaule_" + sd_, part, [cap], gap=0.014, thick=0.010, bevel=0.010, up=-0.25, smooth=2.5, os="Spine2", incline=(G_ + "Arm", 22))
    pk.plate("epaule_t" + sd_, "torse", [cap], gap=0.014, thick=0.010, bevel=0.010, up=-0.25, smooth=2.5, os="Spine2", incline=(G_ + "Arm", 22))
    pk.plate("sangle_" + sd_, "torse", [strap], gap=0.022, thick=0.009, bevel=0.009, smooth=2.5, os="Spine2")
pk.plate("brassard_d", "bras_d", [[98,136],[136,136],[136,188],[98,188]], gap=0.006, thick=0.010, bevel=0.010, os="RightForeArm")
pk.plate("brassard_g", "bras_g", [[484,136],[522,136],[522,188],[484,188]], gap=0.006, thick=0.010, bevel=0.010, os="LeftForeArm")
pk.plate("tassette_d", "torse", [[226,248],[288,248],[288,342],[226,342]], gap=0.012, thick=0.010, bevel=0.010, smooth=3.0, os="RightUpLeg")
pk.plate("tassette_g", "torse", [[332,248],[396,248],[396,342],[332,342]], gap=0.012, thick=0.010, bevel=0.010, smooth=3.0, os="LeftUpLeg")
pk.plate("botte_d", "jambe_d", [[206,492],[300,492],[300,626],[206,626]], gap=0.008, thick=0.012, bevel=0.012, os="RightLeg")
pk.plate("botte_g", "jambe_g", [[320,492],[414,492],[414,626],[320,626]], gap=0.008, thick=0.012, bevel=0.012, os="LeftLeg")
plaques = pk.bake()
import shoe_fb
BOOT = dict(len=0.33, heel_back=0.075, width=0.15, sole=0.032, drop=0.15, collar=0.17, spring=0.010, ivory=[0.78, 0.70, 0.58], sole_w=1.06)
for sd, nm in (("r", "jambe_d"), ("l", "jambe_g")):
    leg = [p for p in h.parts if p["name"] == nm][0]; c0 = leg["C"][-1]
    shoe_fb.build(h, sd, "RightFoot" if sd == "r" else "LeftFoot", (c0[0], c0[2] + 0.004), "boot", BOOT, name="botte")
h.write_manifest(dict(materials=dict(plaques=plaques, cheveux={"albedo": "cheveux.png", "normal": "cheveux_n.png", "normal_strength": 0.45, "rough": 0.72, "spec": 0.2}, botte_dessus={"albedo": "botte_dessus.png", "rough": 0.5, "spec": 0.35}, botte_semelle={"albedo": "botte_semelle.png", "rough": 0.8, "spec": 0.2}, **({'meches': meches} if meches else {}))))
