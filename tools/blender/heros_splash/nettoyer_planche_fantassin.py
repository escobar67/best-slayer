"""Planche face/dos du Fantassin sans ce qui cache le corps : lames du dos, épaulière, cape. Ces pièces sont modélisées à
part ; laissées sur la planche, elles seraient peintes sur la peau et les habits (bras gauche en pierre, croix dans le dos).
    nettoyer(chemin planche) -> image float (H, W, 3)
Face : axe 444 px. Dos : axe 1231 px. Le côté caché (gauche du héros) reprend le côté visible en miroir."""
import numpy as np, cv2
from PIL import Image
def nettoyer(path, ax=444, bx=1231):
    A = np.asarray(Image.open(path).convert("RGB")).copy(); H, W = A.shape[:2]
    # fond : même modèle que build_hero.segment (surface du second degré ajustée sur les bords), sinon une zone effacée d'une
    # teinte unie s'écarte du dégradé et repasse pour du personnage
    yy, xx = np.mgrid[0:H, 0:W]; u = xx / W - 0.5; v = yy / H - 0.5; bande = (xx < 30) | (xx > W - 30) | (yy < 15)
    M = np.stack([np.ones_like(u), u, v, u * u, v * v, u * v], -1); FIT = np.zeros(A.shape, np.float32)
    for c in range(3): FIT[..., c] = M @ np.linalg.lstsq(M[bande], A[..., c][bande].astype(np.float32), rcond=None)[0]
    FIT = np.clip(FIT, 0, 255).astype(np.uint8); bg = np.median(FIT.reshape(-1, 3), 0)
    def fond(poly):
        m = np.zeros((H, W), np.uint8); cv2.fillPoly(m, [np.array(poly, np.int32)], 255); A[m > 0] = FIT[m > 0]
    def miroir(axe, x0, x1, y0, y1):      # colonnes x0..x1 (côté caché) <- miroir du côté visible ; le fond reste le fond de l'endroit
        xs = np.arange(x0, x1); src = A[y0:y1, 2 * axe - xs]; vide = np.abs(src.astype(int) - FIT[y0:y1, 2 * axe - xs].astype(int)).max(2) < 10
        A[y0:y1, xs] = np.where(vide[..., None], FIT[y0:y1, xs], src)
    def colonnes(x0, x1, y0, y1, src0, src1):      # bras caché : répète une tranche de bras nu
        for x in range(min(x0, x1), max(x0, x1)): A[y0:y1, x] = A[y0:y1, src0 + (x % (src1 - src0))]
    # ---- face (coordonnées relevées sur le masque de la planche : axe 444, bras centrés sur y = 187)
    for p in ([(200,20),(380,20),(380,100),(398,120),(405,131),(398,138),(390,145),(350,150),(200,160)], [(280,262),(371,262),(371,350),(280,350)], [(500,20),(680,20),(680,118),(500,118)]): fond(p)
    miroir(ax, ax + 1, 680, 118, 160); miroir(ax, ax + 1, 512, 160, 217); miroir(ax, ax + 1, 680, 217, 472)
    colonnes(512, 622, 158, 218, 625, 665)
    # ---- dos : la croix est retirée du côté visible (retouche), puis le côté visible est recopié en miroir
    for p in ([(1292,20),(1450,20),(1450,146),(1345,146),(1312,140),(1290,128),(1280,118),(1292,100)], [(1299,255),(1370,255),(1370,348),(1307,348),(1299,300)], [(1020,20),(1175,20),(1175,100),(1020,100)]): fond(p)
    m = np.zeros((H, W), np.uint8)
    cv2.line(m, (1312, 128), (bx, 202), 255, 30); cv2.line(m, (bx, 202), (1305, 268), 255, 30); cv2.rectangle(m, (bx - 28, 174), (bx + 28, 230), 255, -1)
    corps = np.abs(A.astype(int) - FIT.astype(int)).max(2) > 12; m[~corps] = 0
    A[:] = cv2.inpaint(A, m, 7, cv2.INPAINT_TELEA)
    miroir(bx, 1020, bx, 100, 158); miroir(bx, 1163, bx, 158, 217); miroir(bx, 1020, bx, 217, 472)
    colonnes(1045, 1163, 156, 218, 990, 1040)
    return A.astype(np.float32) / 255
if __name__ == "__main__":
    import sys; Image.fromarray((nettoyer(sys.argv[1]) * 255).astype(np.uint8)).save(sys.argv[2])
