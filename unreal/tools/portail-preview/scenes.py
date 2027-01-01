"""Prépare les captures (l'ancienne porte est effacée par recopie du décor voisin) puis développe les images rendues.
Voir preview.sh. Une scène : capture, recopies (x0, y0, x1, y1, dx, dy), contour du héros, puis repères de preview.cpp."""
import os
import sys

import cv2
import numpy as np

COUR = "match-severe-contremaitre-cour__vague_1_10s"
RADOME = "match-fantassin-astrarique-radome__vague_2_25s"
FOND = "match-fantassin-crapaud-fonderie__preparation_03s"
FAILLE = "match-demain_9-crapaud-fonderie__vague_2_25s"
HUB = "hub__hub_depart"
P_COUR = [(880, 318, 1112, 432, -216, 0), (880, 425, 1112, 530, 236, 0)]
P_RADOME = [(100, 235, 604, 612, "etire", (4, 98))]
P_FOND = [(48, 305, 362, 500, 392, 0), (48, 490, 362, 540, 0, 0), (1318, 308, 1556, 500, -226, 0), (1318, 490, 1556, 545, -240, 0)]
P_FAILLE = [(758, 245, 846, 520, -92, 0), (758, 520, 842, 740, 96, 0)]
HERO = [(716, 505), (745, 490), (772, 505), (778, 545), (795, 560), (790, 625), (806, 660), (818, 700), (818, 735), (795, 735), (782, 800), (796, 832), (778, 840), (745, 825), (735, 800), (716, 790), (712, 690), (690, 670), (690, 600), (710, 560)]
SCENES = {
    "1_cour_annonce": (COUR, P_COUR, None, 0.66, 260, 9.6, "porte 1000 512 -1 -1 1 3"),
    "1_cour_ouverte": (COUR, P_COUR, None, 2.35, 260, 9.6, "porte 1000 512 1.35 -1 1 3"),
    "1_cour_claque": (COUR, P_COUR, None, 1.1, 260, 9.6, "porte 1000 512 0.14 -1 1 3"),
    "1_cour_sortie": (COUR, P_COUR, None, 3.3, 260, 9.6, "porte 1000 512 2.3 0.07 1 3"),
    "1_cour_ferme": (COUR, P_COUR, None, 5.5, 260, 9.6, "porte 1000 512 4.5 -1 0.5 3"),
    "1_cour_pres": (COUR, P_COUR, None, 2.6, 260, 9.6, "porte 1150 760 1.6 -1 1 3"),
    "2_radome": (RADOME, P_RADOME, None, 3.1, 260, 9.6, "porte 355 580 2.1 -1 1 11"),
    "3_fonderie": (FOND, P_FOND, None, 2.6, 260, 9.6, "porte 208 512 1.6 -1 1 5 porte 1436 520 1.6 -1 1 8"),
    "4_faille": (FAILLE, P_FAILLE, HERO, 3.7, 260, 9.6, "faille 806 735 2.7 -1 1 2"),
    "5_hub_eclair": (HUB, [], None, 9.72, 260, 9.6, "parvis 929 292 101 88 2850"),
    "5_hub": (HUB, [], None, 2.7, 260, 9.6, "parvis 929 292 101 88 2850"),
}


def lin(img):
    """Couleur affichée vers lumière : inverse de la courbe ACES approchée de develop()."""
    y = np.clip((img[..., ::-1] / 255.0) ** 2.2, 0, 0.985)
    a, b, c = 2.43 * y - 2.51, 0.59 * y - 0.03, 0.14 * y
    return ((-b - np.sqrt(np.maximum(b * b - 4 * a * c, 0))) / (2 * a)).astype(np.float32)


def develop(x, before):
    # Seule la lumière ajoutée fait un halo : celui de la capture y est déjà
    glow = np.clip(np.clip(x - 1.0, 0, 6) - np.clip(before - 1.0, 0, 6), 0, 6)
    x = x + sum(k * cv2.GaussianBlur(glow, (0, 0), s) for s, k in ((4, 0.25), (14, 0.14), (36, 0.06)))
    y = np.clip((x * (2.51 * x + 0.03)) / (x * (2.43 * x + 0.59) + 0.14), 0, 1)
    return (np.power(y, 1 / 2.2) * 255).astype(np.uint8)[..., ::-1]


def decor(shot, patches, hero, shots):
    """La capture sans l'ancienne porte, et ce qui passe devant la nouvelle."""
    img = cv2.imread(os.path.join(shots, shot + ".png")).astype(np.float32)
    src = img.copy()
    for x0, y0, x1, y1, dx, dy in patches:
        if dx == "etire":  # bande propre étirée : ici le décor est fait de lignes horizontales
            src[y0:y1, x0:x1] = cv2.resize(src[y0:y1, dy[0]:dy[1]], (x1 - x0, y1 - y0), interpolation=cv2.INTER_CUBIC)
            dx = dy = 0
        m = np.zeros(img.shape[:2], np.float32)
        m[y0 + 6:y1 - 6, x0 + 6:x1 - 6] = 1
        m = cv2.GaussianBlur(m, (0, 0), 5 if x1 - x0 < 400 else 22)[..., None]
        img = img * (1 - m) + np.roll(src, (-dy, -dx), (0, 1)) * m
    mask = np.zeros(img.shape[:2], np.float32)
    if hero:
        soft = np.zeros_like(mask)
        cv2.fillPoly(soft, [np.array(hero)], 1.0)
        mask = cv2.GaussianBlur(soft, (0, 0), 1.2)
        img = img * (1 - mask[..., None]) + src * mask[..., None]
    if shot == FAILLE:
        mask[124:252, 652:1268] = 0.8  # le bandeau du HUD passe devant
    return img, mask


def main():
    step, shots, tmp, dest, only = sys.argv[1:6]
    os.makedirs(dest, exist_ok=True)
    lists = []
    for name, (shot, patches, hero, at, high, pitch, marks) in SCENES.items():
        if not any(o in name for o in only.split(",")):
            continue
        base = os.path.join(tmp, name)
        if step == "apres":
            out = develop(np.fromfile(base + ".out", np.float32).reshape(1080, 1920, 3), np.fromfile(base + ".in", np.float32).reshape(1080, 1920, 3))
            cv2.imwrite(os.path.join(dest, name + ".png"), out)
            print(name, int((out.min(axis=2) >= 226).sum()), "pixels brûlés")
            continue
        img, mask = decor(shot, patches, hero, shots)
        if "parvis" in marks:
            cv2.ellipse(img, (929, 292), (105, 92), 0, 0, 360, (8, 6, 4), -1, cv2.LINE_AA)
        cv2.imwrite(os.path.join(dest, name + "_fond.png"), img)
        lin(img).tofile(base + ".in")
        mask.tofile(base + ".mask")
        with open(base + ".txt", "w") as f:
            f.write(f"{base}.out {base}.in {base}.mask {at} {high} {pitch} {marks}\n")
        lists.append(base + ".txt")
    if step == "avant":
        open(os.path.join(tmp, "listes.txt"), "w").write("\n".join(lists) + "\n")


if __name__ == "__main__":
    main()
