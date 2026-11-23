"""Épée du Fantassin d'après le splash art `design/art/f4-le-deserteur-v3-corruption.png` : lame taillée (affinée de 20 %, voir FIN), pierre grise
près de la garde puis cristal bleu-vert veiné de turquoise, pointe en biseau, garde de laiton à blocs, poignée bandée.

    python3 epee_fantassin.py <sortie.glb>      # assets/models/weapons/wpn_epee_fantassin.glb

Repère de l'arme (celui du GLB du jeu, que `player.gd` pose dans la main droite) : X = largeur, Y = épaisseur, Z = longueur
dans Blender (Y = longueur une fois exportée). La poignée va de z = -0,26 à 0, la garde est à z = 0, la pointe à z = 1,07.
Un seul objet `Epee`, une seule surface : `player.gd` duplique son matériau pour régler la lueur de la lame."""
import math, os, sys, tempfile
import numpy as np
from scipy import ndimage as ndi
from PIL import Image
TW, TH = 512, 1024
LAME = dict(u=(0.02, 0.50), v=(0.02, 0.98), x=(-0.125, 0.125), z=(0.03, 1.09))
TUILE = dict(laiton=(0.56, 0.04, 0.76, 0.34), fer=(0.78, 0.04, 0.98, 0.34), cuir=(0.56, 0.40, 0.98, 0.70))
FIN = 0.80      # lame et garde affinées de 20 % par rapport au splash art (demande de Juan David, 2026-11-23) : 17 cm de large au lieu de 21
ZS = np.array([0.05, 0.20, 0.38, 0.56, 0.72, 0.86, 0.96, 1.03, 1.07]); XL = np.array([-0.074, -0.092, -0.102, -0.105, -0.102, -0.092, -0.078, -0.064, -0.054]); XR = np.array([0.074, 0.092, 0.105, 0.106, 0.098, 0.070, 0.028, -0.022, -0.050]); XL = XL * FIN; XR = XR * FIN
def uv_lame(x, z): return np.stack([LAME["u"][0] + (x - LAME["x"][0]) / (LAME["x"][1] - LAME["x"][0]) * (LAME["u"][1] - LAME["u"][0]), LAME["v"][0] + (z - LAME["z"][0]) / (LAME["z"][1] - LAME["z"][0]) * (LAME["v"][1] - LAME["v"][0])], -1)


class Maillage:
    def __init__(self): self.V = []; self.F = []; self.UV = []
    def ajoute(self, V, F, UV): o = len(self.V); self.V += [tuple(map(float, v)) for v in V]; self.UV += [tuple(map(float, u)) for u in UV]; self.F += [[o + i for i in f] for f in F]
    def boite(self, c, d, tuile, biseau=0.0):
        """Boîte alignée sur les axes : centre, demi-côtés (x, y, z) ; arêtes des faces ±Y chanfreinées."""
        c = np.array(c, float); d = np.array(d, float); b = biseau; u0, v0, u1, v1 = TUILE[tuile]; V = []; F = []
        sg = [(-1, -1), (1, -1), (1, 1), (-1, 1)]
        for y, k in ((-d[1], 1 - b / max(d[0], 1e-9)), (-d[1] + b, 1), (d[1] - b, 1), (d[1], 1 - b / max(d[0], 1e-9))):
            kz = 1 - b / max(d[2], 1e-9) if k != 1 else 1
            V += [(c[0] + sx * d[0] * k, c[1] + y, c[2] + sz * d[2] * kz) for sx, sz in sg]
        F = [[0, 1, 2, 3]] + [[r * 4 + i, r * 4 + (i + 1) % 4, (r + 1) * 4 + (i + 1) % 4, (r + 1) * 4 + i] for r in range(3) for i in range(4)] + [[15, 14, 13, 12]]
        V = np.array(V); L = V - c; UV = np.stack([u0 + (0.5 + 0.42 * (L[:, 0] / max(d[0], 1e-9)) + 0.06 * L[:, 1] / max(d[1], 1e-9)) * (u1 - u0), v0 + (0.5 + 0.42 * (L[:, 2] / max(d[2], 1e-9)) + 0.06 * L[:, 1] / max(d[1], 1e-9)) * (v1 - v0)], 1)
        self.ajoute(V, F, UV)
    def tube(self, z0, z1, rx, ry, tuile, n=8, anneaux=()):
        """Poignée à pans : sections elliptiques ; anneaux = [(z, gonflement)] (tours de bande en relief)."""
        zs = sorted(set([z0, z1] + [z + dz for z, _ in anneaux for dz in (-0.012, -0.006, 0.006, 0.012)])); u0, v0, u1, v1 = TUILE[tuile]; V = []; UV = []
        for z in zs:
            g = 1 + max([gf for za, gf in anneaux if abs(z - za) < 0.009] + [0.0])
            for k in range(n): a = 2 * math.pi * (k + 0.5) / n; V.append((rx * g * math.cos(a), ry * g * math.sin(a), z)); UV.append((u0 + (u1 - u0) * k / n, v0 + (v1 - v0) * (z - z0) / (z1 - z0)))
        m = len(zs); F = [[r * n + k, r * n + (k + 1) % n, (r + 1) * n + (k + 1) % n, (r + 1) * n + k] for r in range(m - 1) for k in range(n)]; self.ajoute(V, F, UV)


def lame(M, ep=0.016, rng=None):
    """Lame à facettes : tranchants (épaisseur nulle), biseaux, méplat avec une arête centrale irrégulière."""
    # Une rangée de sommets tous les 3 cm : `player.gd` (_blade_section) mesure la largeur de la lame sur les sommets d'une
    # tranche de ± 2 % de la longueur ; avec les seuls points du contour il n'en trouvait aucun et prenait sa valeur de repli.
    rng = rng or np.random.default_rng(3); dec = rng.uniform(-0.012, 0.012, len(ZS)) * ((XR - XL) > 0.05); Z = np.unique(np.concatenate([ZS, np.arange(ZS[0], ZS[-1], 0.03)])); n = len(Z)
    xl = np.interp(Z, ZS, XL); xr = np.interp(Z, ZS, XR); larg = xr - xl; ret = np.minimum(0.034, larg * 0.36); arete = (xl + xr) / 2 + np.interp(Z, ZS, dec)
    t = ep * np.clip(larg / 0.12, 0.25, 1.0); t[0] = ep; V = []; col = lambda r, c: r * 8 + c
    for i in range(n):      # 0 tranchant gauche, 1-3 face avant (biseau g, arête, biseau d), 4 tranchant droit, 5-7 face arrière
        z = Z[i]; V += [(xl[i], 0, z), (xl[i] + ret[i], -t[i], z), (arete[i], -t[i] * 1.22, z), (xr[i] - ret[i], -t[i], z), (xr[i], 0, z), (xr[i] - ret[i], t[i], z), (arete[i], t[i] * 1.22, z), (xl[i] + ret[i], t[i], z)]
    F = [[col(i, c), col(i, (c + 1) % 8), col(i + 1, (c + 1) % 8), col(i + 1, c)] for i in range(n - 1) for c in range(8)] + [[col(0, c) for c in range(8)][::-1], [col(n - 1, c) for c in range(8)]]
    V = np.array(V); M.ajoute(V, F, uv_lame(V[:, 0], V[:, 2]))


def construire():
    M = Maillage(); lame(M)
    # garde : barre de fer, blocs de laiton aux bouts, collier de laiton qui pince la lame (languettes sur les deux faces)
    M.boite((0, 0, 0.022), (0.108 * FIN, 0.020, 0.022), "fer", 0.005)
    for sx in (-1, 1): M.boite((sx * 0.110 * FIN, 0, 0.022), (0.025, 0.027, 0.029), "laiton", 0.006)
    M.boite((0, 0, 0.030), (0.062 * FIN, 0.027, 0.034), "laiton", 0.006); M.boite((0.0, 0, 0.100), (0.040 * FIN, 0.023, 0.046), "laiton", 0.005); M.boite((-0.045 * FIN, 0, 0.082), (0.020 * FIN, 0.0215, 0.028), "laiton", 0.004)
    # poignée bandée, viroles et pommeau carré
    M.tube(-0.262, -0.004, 0.0195, 0.0165, "cuir", anneaux=[(-0.235, 0.10), (-0.19, 0.08), (-0.145, 0.10), (-0.10, 0.08), (-0.055, 0.10)])
    M.boite((0, 0, -0.014), (0.028, 0.024, 0.012), "laiton", 0.004); M.boite((0, 0, -0.262), (0.027, 0.023, 0.010), "laiton", 0.004); M.boite((0, 0, -0.288), (0.022, 0.020, 0.018), "fer", 0.005); M.boite((0.012, 0, -0.288), (0.016, 0.0225, 0.012), "laiton", 0.003)
    return M


def textures(dossier):
    import cv2
    rng = np.random.default_rng(12); br = lambda s, sh=(TH, TW): (lambda g: g / g.std())(ndi.gaussian_filter(rng.standard_normal(sh), s))
    img = np.zeros((TH, TW, 3)) + 0.05; emi = np.zeros((TH, TW, 3)); haut = np.zeros((TH, TW)); CY = np.array([0.20, 0.95, 0.92])
    yy, xx = np.mgrid[0:TH, 0:TW]; u = (xx + 0.5) / TW; v = 1 - (yy + 0.5) / TH
    x = LAME["x"][0] + (u - LAME["u"][0]) / (LAME["u"][1] - LAME["u"][0]) * (LAME["x"][1] - LAME["x"][0]); z = LAME["z"][0] + (v - LAME["v"][0]) / (LAME["v"][1] - LAME["v"][0]) * (LAME["z"][1] - LAME["z"][0])
    dans = (u < 0.52) & (x > np.interp(z, ZS, XL) - 0.004) & (x < np.interp(z, ZS, XR) + 0.004) & (z > 0.03) & (z < 1.075)
    px = (LAME["x"][1] - LAME["x"][0]) / ((LAME["u"][1] - LAME["u"][0]) * TW); bord = ndi.distance_transform_edt(dans) * px      # distance au tranchant (m)
    # cassure en dents de scie entre la pierre (près de la garde) et le cristal
    zb = 0.40 + 0.055 * (np.abs(((x * 21) % 1.0) - 0.5) * 2 - 0.5) + 0.03 * np.sin(x * 70) + 0.05 * (x + 0.02) * 4; pierre = z < zb
    g = 0.05 * br(1.5) + 0.07 * br(7) + 0.09 * br(30); col_p = np.array([0.43, 0.42, 0.405]) * (1 + g)[..., None]
    ta = np.clip(br(16) - 0.9, 0, 1); col_p = col_p * (1 - 0.75 * ta[..., None]) + np.array([0.36, 0.19, 0.10]) * 0.75 * ta[..., None]
    piq = np.clip(ndi.gaussian_filter((rng.uniform(size=(TH, TW)) > 0.997).astype(float), 1.5) * 20, 0, 0.8); col_p *= (1 - piq[..., None])
    for cx_, cz_ in ((-0.05, 0.19), (0.05, 0.19), (-0.055, 0.30), (0.06, 0.31), (0.0, 0.25)):      # rivets
        d = np.hypot(x - cx_ * FIN, z - cz_); m = np.clip(1.6 - d / 0.004, 0, 1); col_p = col_p * (1 - m[..., None]) + np.array([0.22, 0.17, 0.13]) * m[..., None]; haut += m * 2
    fac = np.round(br(20) * 1.6) / 1.6; col_c = np.array([0.030, 0.150, 0.185]) * (1 + 0.30 * fac + 0.10 * br(3))[..., None] + np.array([0.02, 0.10, 0.11]) * np.clip(1 - bord / 0.03, 0, 1)[..., None]
    col = np.where(pierre[..., None], col_p, col_c) * (0.82 + 0.18 * np.clip(bord / 0.03, 0, 1))[..., None]
    # veines turquoise : un tronc qui part de la cassure vers la pointe, des branches, quelques fêlures dans la pierre
    to_px = lambda X, Z: (int((LAME["u"][0] + (X - LAME["x"][0]) / (LAME["x"][1] - LAME["x"][0]) * (LAME["u"][1] - LAME["u"][0])) * TW), int((1 - (LAME["v"][0] + (Z - LAME["z"][0]) / (LAME["z"][1] - LAME["z"][0]) * (LAME["v"][1] - LAME["v"][0]))) * TH))
    tr = np.zeros((TH, TW), np.uint8)
    def veine(X, Z, cap, n, ep, pas=0.035, branche=0.35):
        pts = [to_px(X, Z)]
        for _ in range(n):
            cap += rng.uniform(-0.55, 0.55); cap = np.clip(cap, -1.0, 1.0); X += math.sin(cap) * pas; Z += math.cos(cap) * pas; ctr = (np.interp(Z, ZS, XL) + np.interp(Z, ZS, XR)) / 2; X += (ctr - X) * 0.25
            if Z > 1.06: break
            pts.append(to_px(X, Z))
            if rng.uniform() < branche and ep > 1: veine(X, Z, cap + rng.choice([-1, 1]) * rng.uniform(0.7, 1.2), int(rng.integers(2, 5)), ep - 1, pas * 0.8, 0.0)
        cv2.polylines(tr, [np.array(pts, np.int32)], False, 255, ep, cv2.LINE_AA)
    veine(0.01 * FIN, 0.43, 0.0, 30, 3, pas=0.04); veine(-0.05 * FIN, 0.42, 0.2, 9, 2); veine(0.06 * FIN, 0.44, -0.3, 8, 2); veine(-0.02 * FIN, 0.33, 2.6, 4, 1, branche=0.0); veine(0.04 * FIN, 0.36, 3.4, 3, 1, branche=0.0)
    trait = ndi.gaussian_filter(tr / 255.0, 0.9) * dans; halo = ndi.gaussian_filter(tr / 255.0, 6) * 1.8 * dans; cass = np.exp(-((z - zb) / 0.006) ** 2) * dans * 0.8
    lueur = np.clip(trait + cass, 0, 1); col = col * (1 - np.clip(halo, 0, 0.4)[..., None]) + CY * np.clip(halo * 0.45 + lueur, 0, 1)[..., None] * 0.9
    img[dans] = col[dans]; emi[dans] = (np.clip(lueur + halo * 0.22, 0, 1)[..., None] * CY)[dans]; haut += np.where(pierre, g * 5 - piq, fac * 0.8) - trait * 2
    # tuiles : laiton, fer, cuir bandé (rayures en travers de la poignée)
    def tuile(nom, fn):
        u0, v0, u1, v1 = TUILE[nom]; a, b_, c, d = int((1 - v1) * TH), int((1 - v0) * TH), int(u0 * TW), int(u1 * TW); img[a:b_, c:d] = fn((b_ - a, d - c))
    tuile("laiton", lambda sh: np.array([0.36, 0.255, 0.105]) * (1 + 0.10 * br(1.5, sh) + 0.16 * br(10, sh))[..., None] * (1 - 0.5 * np.clip(br(8, sh) - 0.9, 0, 1))[..., None])
    tuile("fer", lambda sh: np.array([0.20, 0.185, 0.18]) * (1 + 0.12 * br(1.5, sh) + 0.15 * br(9, sh))[..., None] + np.array([0.20, 0.09, 0.04]) * np.clip(br(7, sh) - 0.8, 0, 1)[..., None] * 0.6)
    tuile("cuir", lambda sh: np.array([0.085, 0.07, 0.065]) * (1 + 0.12 * br(1.2, sh) - 0.45 * np.exp(-((((np.mgrid[0:sh[0], 0:sh[1]][0] / sh[0] * 9) % 1.0) - 0.5) / 0.10) ** 2))[..., None])
    Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8)).save(os.path.join(dossier, "epee.png")); Image.fromarray((np.clip(emi, 0, 1) * 255).astype(np.uint8)).save(os.path.join(dossier, "epee_emission.png"))
    gy, gx = np.gradient(ndi.gaussian_filter(haut, 0.8)); nm = np.stack([-gx * 1.6, gy * 1.6, np.ones_like(haut)], -1); nm /= np.linalg.norm(nm, axis=-1, keepdims=True); Image.fromarray(((nm * 0.5 + 0.5) * 255).astype(np.uint8)).save(os.path.join(dossier, "epee_n.png"))


def exporter(sortie):
    import bpy, bmesh
    tmp = tempfile.mkdtemp(); textures(tmp); M = construire()
    for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
    me = bpy.data.meshes.new("Epee"); me.from_pydata(M.V, [], M.F); me.update(); uv = np.array([M.UV[i] for f in M.F for i in f], np.float32); me.uv_layers.new(name="UVMap").data.foreach_set("uv", uv.ravel())
    bm = bmesh.new(); bm.from_mesh(me); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free(); me.polygons.foreach_set("use_smooth", [False] * len(me.polygons))
    m = bpy.data.materials.new("sword"); m.use_nodes = True; nt = m.node_tree; bs = next(n for n in nt.nodes if n.type == 'BSDF_PRINCIPLED'); sk = lambda *names: next(s for s in bs.inputs if s.name in names)
    def tex(nom, couleur=True):
        t = nt.nodes.new("ShaderNodeTexImage"); t.image = bpy.data.images.load(os.path.join(tmp, nom)); t.image.pack()
        if not couleur: t.image.colorspace_settings.name = "Non-Color"
        return t
    nt.links.new(tex("epee.png").outputs[0], sk("Base Color")); nt.links.new(tex("epee_emission.png").outputs[0], sk("Emission Color", "Emission")); sk("Emission Strength").default_value = 1.0
    nmn = nt.nodes.new("ShaderNodeNormalMap"); nmn.inputs["Strength"].default_value = 0.8; nt.links.new(tex("epee_n.png", False).outputs[0], nmn.inputs["Color"]); nt.links.new(nmn.outputs[0], sk("Normal"))
    sk("Roughness").default_value = 0.5; sk("Metallic").default_value = 0.25; me.materials.append(m)
    o = bpy.data.objects.new("Epee", me); bpy.context.scene.collection.objects.link(o); o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.gltf(filepath=sortie, export_format='GLB', use_selection=True, export_animations=False, export_image_format='WEBP', export_yup=True, export_apply=False)
    V = np.array(M.V); print("épée :", len(M.V), "sommets,", sum(len(f) - 2 for f in M.F), "triangles | largeur %.3f m, épaisseur %.3f m, de z = %.3f à %.3f m" % (np.ptp(V[:, 0]), np.ptp(V[:, 1]), V[:, 2].min(), V[:, 2].max()), "->", sortie)


if __name__ == "__main__": exporter(os.path.abspath(sys.argv[1]))
