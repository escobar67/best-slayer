"""Aperçu de portail.hlsl sur de vraies captures, sans Unreal : python3 ombre.py <sortie> <captures> [filtre,filtre]
Suite d'images : python3 ombre.py <sortie> <captures> film porte|hub <part> <parts>.
La capture redevient de la lumière (courbe ACES inversée), le shader s'y ajoute, puis halo et courbe : scenes.py > lin, develop."""
import json
import os
import subprocess
import sys
import tempfile

import cv2
import numpy as np

import scenes as S

ICI = os.path.dirname(os.path.abspath(__file__))
DATA = os.path.join(ICI, "..", "..", "BestSlayer", "Data")
HUB = """
uniform vec2 Coin;
void main() {
  vec2 px = gl_FragCoord.xy + Coin; vec3 fond = texelFetch(Fond, ivec2(px), 0).rgb;
  // A : centre x, y, demi-axes (px) ; B.x : distance (m)
  float m = B.x / Focale; vec2 p = vec2(px.x - A.x, A.y - px.y) * m; vec2 demi = A.zw * m;
  vec3 oeil = vec3(C.xy, -B.x);
  MOYENNE(o, PorteArene(p, demi, oeil, Tps, Teinte))
  // Lampe de la Porte sur les pierres et les marches (dans le jeu : une vraie lumière)
  vec2 q = p / demi; float r = length(q);
  float lampe = (1.0 - o.a) * smoothstep(1.0, 1.35, r) * smoothstep(5.0, 1.0, r) / (0.35 + pow(max(r - 0.9, 0.0) * 2.2, 2.0));
  fond += (0.006 + fond) * Teinte * lampe * 0.75 * B.y * step(-2.2, -abs(q.x));
  vec4 v = PorteSouffle(p, demi, Tps, Teinte);
  Sortie = vec4((fond * (1.0 - o.a) + o.rgb) * (1.0 - v.a) + v.rgb, 1.0);
}
"""
TEAR = """
uniform vec2 Coin;
void main() {
  vec2 px = gl_FragCoord.xy + Coin; vec3 fond = texelFetch(Fond, ivec2(px), 0).rgb;
  // A : pied x, y (px), ouverture, souffle ; B : hauteur, demi-largeur, graine, largeur de Faille ; C : hauteur de l'oeil
  float c = cos(Tangage), s = sin(Tangage);
  vec3 dir = vec3((px.x - Taille.x * 0.5) / Focale, -s - c * (px.y - Taille.y * 0.5) / Focale, c - s * (px.y - Taille.y * 0.5) / Focale);
  vec3 pied = vec3((A.x - Taille.x * 0.5) / Focale, -s - c * (A.y - Taille.y * 0.5) / Focale, c - s * (A.y - Taille.y * 0.5) / Focale);
  pied *= C.x / -pied.y;
  float loin = length(pied.xz); vec2 av = pied.xz / loin; vec2 co = vec2(av.y, -av.x);
  float k = loin / dot(dir.xz, av);
  vec3 h = dir * k; vec2 p = vec2(dot(h.xz - pied.xz, co), h.y + C.x);
  MOYENNE(o, Dechirure(p, vec3(0.0, C.x, -loin), Tps, Teinte, B.x, B.y, A.z, A.w, B.z))
  // Lampe de la porte au sol
  if (dir.y < -0.02) { vec3 g = dir * (C.x / -dir.y); vec3 l = pied + vec3(-av.x * 1.1, 1.9, -av.y * 1.1) - g; float q = dot(l, l); fond += (0.02 + fond) * Teinte * C.y * (0.15 + A.z + A.w) * 1.9 / q / sqrt(q) * pow(max(1.0 - q / 60.0, 0.0), 2.0) * 1.5; }
  Sortie = vec4(mix(fond * (1.0 - o.a) + o.rgb, fond, C.z * texelFetch(Fond, ivec2(px), 0).r * 0.0), 1.0);
}
"""
# Le jeu change le tirage à chaque image et son antialiasing en fait la moyenne : ici, quelques tirages d'un coup
TIRAGES = int(os.environ.get("BS_TIRAGES", "4"))
GRAIN = """
#define MOYENNE(o, appel) vec4 o = vec4(0.0); for (int j = 0; j < %d; j++) { Grain = fract(52.9829189 * fract(dot(gl_FragCoord.xy + 5.588 * float(j), vec2(0.06711056, 0.00583715)))); o += appel; } o /= %d.0;
""" % (TIRAGES, TIRAGES)
SCENES = {"hub": HUB, "porte": TEAR}
VUES = {
    # nom : capture, temps, arène, agrandissement, réglages
    "hub_loin": ("hub__hub_depart", 2.7, "fonderie", 1, (929, 292, 101, 88), 28.5),
    "hub_pres": ("hub__hub_depart", 2.7, "fonderie", 4, (929, 292, 101, 88), 28.5),
    "hub_cour": ("hub__hub_depart", 5.2, "cour", 4, (929, 292, 101, 88), 28.5),
}


ROUGE, VIOLET = (0.68, 0.007, 0.011), (0.37, 0.107, 1.0)
PORTES = {
    # nom : scène de scenes.py, temps, pied (px), ouverture, souffle, hauteur, demi-largeur, graine, teinte
    "porte_cour": ("1_cour_ouverte", 2.35, (1000, 512), 1.0, 0.0, 4.7, 1.25, 3.0, ROUGE),
    "porte_pres": ("1_cour_ouverte", 2.6, (1150, 760), 1.0, 0.0, 4.7, 1.25, 3.0, ROUGE),
    "porte_annonce": ("1_cour_ouverte", 0.6, (1150, 760), 0.0, 0.0, 4.7, 1.25, 3.0, ROUGE),
    "porte_radome": ("2_radome", 3.1, (355, 580), 1.0, 0.0, 4.7, 1.25, 11.0, ROUGE),
    "porte_sortie": ("1_cour_ouverte", 3.37, (1150, 760), 1.1, 0.8, 4.7, 1.25, 3.0, ROUGE),
    "porte_fonderie": ("3_fonderie", 2.6, (208, 512), 1.0, 0.0, 4.7, 1.25, 5.0, ROUGE),
    "porte_faille": ("4_faille", 3.7, (806, 735), 1.0, 0.0, 5.2, 1.0, 2.0, VIOLET),
}


def ciel(img, centre, axes):
    """Efface l'ancien portail : dans le jeu, on voit le ciel du parvis derrière la Porte (dégradé relevé sur la capture)."""
    trou = np.zeros(img.shape[:2], np.float32)
    cv2.ellipse(trou, centre, axes, 0, 0, 360, 1.0, -1, cv2.LINE_AA)
    trou = cv2.GaussianBlur(trou, (0, 0), axes[0] * 0.008)
    k = np.clip((np.arange(img.shape[0]) - centre[1] + axes[1]) / (2.0 * axes[1]), 0, 1)[:, None, None]
    fond = np.array([93, 71, 59]) * (1 - k) + np.array([82, 61, 50]) * k
    return (img * (1 - trou[..., None]) + fond * trou[..., None]).astype(np.uint8)


def main():
    dest, shots = sys.argv[1:3]
    only = sys.argv[3].split(",") if len(sys.argv) > 3 else [""]
    os.makedirs(dest, exist_ok=True)
    tmp = tempfile.mkdtemp()
    job = {"bruit": os.path.join(DATA, "matieres_effets", "portail_bruit.png"), "scenes": SCENES, "grain": GRAIN, "vues": []}
    todo = []
    for name, (shot, t, arene, k, a, dist) in VUES.items():
        if not any(o in name for o in only):
            continue
        img = cv2.imread(os.path.join(shots, shot + ".png"))
        cx, cy, hx, hy = a
        # tangage de la caméra du parvis : 9,6 degrés vers le bas
        oeil = [(960 - cx) / 777.0 * dist, -dist * np.tan(np.arctan((540 - cy) / 777.0) - np.radians(9.6)), 0, 0]
        if k > 1:  # de près : la capture agrandie autour de la Porte
            w, h = 1920 // k, 1080 // k
            x0, y0 = int(cx - w / 2), max(int(cy - h / 2), 0)
            img = cv2.resize(img[y0:y0 + h, x0:x0 + w], (1920, 1080), interpolation=cv2.INTER_LANCZOS4)
            cx, cy, hx, hy = (cx - x0) * k, (cy - y0) * k, hx * k, hy * k
        img = ciel(img, (int(cx), int(cy)), (int(hx * 1.06), int(hy * 1.06)))
        base = S.lin(img.astype(np.float32))
        back, out = os.path.join(tmp, name + ".in"), os.path.join(tmp, name + ".out")
        base.tofile(back)
        x0, x1, y0, y1 = max(int(cx - hx * 2.2), 0), min(int(cx + hx * 2.2), 1920), max(int(cy - hy * 2.2), 0), min(int(cy + hy * 2.8), 1080)
        job["vues"].append({"scene": "hub", "t": t, "arene": os.path.join(DATA, "maps", arene + ".jpg"), "fond": back, "taille": [1920, 1080], "zone": [x0, y0, x1 - x0, y1 - y0],
                            "focale": 777.0 * k, "A": [cx, cy, hx, hy], "B": [dist, 1, 0, 0], "C": oeil, "teinte": [0.2, 0.62, 0.72], "sortie": out})
        todo.append((name, base, out, (x0, y0, x1, y1), None))
    for name, (scene, t, (fx, fy), ouvert, souffle, haut, large, graine, teinte) in PORTES.items():
        if not any(o in name for o in only):
            continue
        shot, patches, hero, _, _, pitch, _ = S.SCENES[scene]
        img, mask = S.decor(shot, patches, hero, shots)
        base = S.lin(img)
        back, out = os.path.join(tmp, name + ".in"), os.path.join(tmp, name + ".out")
        base.tofile(back)
        job["vues"].append({"scene": "porte", "t": t, "fond": back, "taille": [1920, 1080], "zone": [0, 0, 1920, 1080], "focale": 777.0, "tangage": float(np.radians(pitch)),
                            "A": [fx, fy, ouvert, souffle], "B": [haut, large, graine, 0], "C": [2.6, 1, 0, 0], "teinte": teinte, "sortie": out})
        todo.append((name, base, out, (0, 0, 1920, 1080), mask))
    path = os.path.join(tmp, "travail.json")
    json.dump(job, open(path, "w"))
    subprocess.run(["node", os.path.join(ICI, "ombre.js"), path], check=True)
    for name, base, out, (x0, y0, x1, y1), mask in todo:
        full = base.copy()
        full[y0:y1, x0:x1] = np.fromfile(out, np.float32).reshape(y1 - y0, x1 - x0, 4)[..., :3]
        if mask is not None:
            full = full * (1 - mask[..., None]) + base * mask[..., None]
        cv2.imwrite(os.path.join(dest, name + ".png"), S.develop(full, base))


def film(dest, shots, kind, part, parts):
    """Suite d'images : « porte » (annonce, ouverture, sortie d'un monstre) ou « hub ». part sur parts : à lancer côte à côte."""
    fps, total = 20, 80 if kind == "porte" else 60
    os.makedirs(dest, exist_ok=True)
    tmp = tempfile.mkdtemp()
    job = {"bruit": os.path.join(DATA, "matieres_effets", "portail_bruit.png"), "scenes": SCENES, "grain": GRAIN, "vues": []}
    if kind == "porte":
        shot, patches, hero, _, _, pitch, _ = S.SCENES["1_cour_ouverte"]
        img, mask = S.decor(shot, patches, hero, shots)
        zone = (560, 0, 1640, 860)
    else:
        img = cv2.imread(os.path.join(shots, "hub__hub_depart.png"))[157:427, 689:1169]
        img, mask = cv2.resize(img, (1920, 1080), interpolation=cv2.INTER_LANCZOS4), None
        img = ciel(img, (960, 540), (428, 373))
        zone = (420, 110, 1500, 970)
    # À moitié de la taille : quatre fois plus vite, assez pour juger le mouvement
    base = cv2.resize(S.lin(img.astype(np.float32)), (960, 540), interpolation=cv2.INTER_AREA)
    mask = None if mask is None else cv2.resize(mask.astype(np.float32), (960, 540), interpolation=cv2.INTER_AREA)
    x0, y0, x1, y1 = (v // 2 for v in zone)
    back = os.path.join(tmp, "fond")
    base.tofile(back)
    frames = [i for i in range(total) if i % parts == part]
    for i in frames:
        t = i / fps
        vue = {"t": t + 2.0, "fond": back, "taille": [960, 540], "zone": [x0, y0, x1 - x0, y1 - y0], "sortie": os.path.join(tmp, "%03d.out" % i)}
        if kind == "porte":
            # Mêmes courbes que BSAaaTear::CrackAt, OpenAt, Surge et Pane
            crack, o, s = min(t / 0.22, 1.0) ** 2, t - 1.0, t - 2.2
            ouvert = 0.0 if o < 0 else max(1 - np.exp(-2.6 * o / 0.35) * np.cos(4.6 * o / 0.35), 0) * (1 - 0.07 * (0.5 - 0.5 * np.cos(o * 2.2)))
            omen = (1 - min(ouvert, 1)) * (0.35 + 0.35 * np.sin(2 * np.pi * 1.5 * t))
            elan = max(omen, np.exp(-7 * o) if o >= 0 else 0, max(1 - s / 0.45, 0) ** 2 if s >= 0 else 0)
            vue.update({"scene": "porte", "focale": 388.5, "tangage": float(np.radians(pitch)), "A": [575, 380, float(ouvert), float(elan)], "B": [4.7, 1.265, 3.0, 0],
                        "C": [2.6, 1, 0, 0], "teinte": ROUGE, "vu": [float(1 - crack), 1.0]})
        else:
            _, _, _, _, (cx, cy, hx, hy), dist = VUES["hub_pres"]
            # L'œil va de gauche à droite : l'arène glisse derrière la brèche
            oeil = [(960 - cx) / 777.0 * dist + 5.0 * np.sin(2 * np.pi * t / 3.0), -dist * np.tan(np.arctan((540 - cy) / 777.0) - np.radians(9.6)), 0, 0]
            vue.update({"scene": "hub", "arene": os.path.join(DATA, "maps", "fonderie.jpg"), "focale": 777.0 * 2, "A": [480, 270, hx * 2, hy * 2], "B": [dist, 1, 0, 0], "C": oeil,
                        "teinte": [0.2, 0.62, 0.72]})
        job["vues"].append(vue)
    path = os.path.join(tmp, "travail.json")
    json.dump(job, open(path, "w"))
    subprocess.run(["node", os.path.join(ICI, "ombre.js"), path], check=True, stdout=subprocess.DEVNULL)
    for i, vue in zip(frames, job["vues"]):
        part_lit, crop = np.fromfile(vue["sortie"], np.float32).reshape(y1 - y0, x1 - x0, 4)[..., :3], base[y0:y1, x0:x1]
        if mask is not None:
            m = mask[y0:y1, x0:x1, None]
            part_lit = part_lit * (1 - m) + crop * m
        cv2.imwrite(os.path.join(dest, "%s_%03d.png" % (kind, i)), S.develop(part_lit, crop))


if __name__ == "__main__":
    if sys.argv[3:4] == ["film"]:
        film(sys.argv[1], sys.argv[2], sys.argv[4], int(sys.argv[5]), int(sys.argv[6]))
    else:
        main()
