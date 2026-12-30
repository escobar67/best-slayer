"""Nœuds HLSL de la matière de près (V5, V12) dans le matériau maître des personnages (setup_materials.py > build_master).

Le calcul est dans matieres/matiere.hlsl ; ici, seulement les entrées, les lectures d'images et l'ordre des nœuds. Un modèle sans masque
(zones noires) garde exactement son rendu d'avant : tous les effets sont multipliés par la force de sa zone.

Deux niveaux de calcul :
  complet  boss et héros : masque, bruit, carte des pièces (soudures, plaques, coulures posées à la main), planche sur deux plans, poudre ;
  simple   ennemi ordinaire, et tout le monde en qualité Moyenne : masque, bruit, planche sur un plan. Au loin, plus rien.
En qualité Basse, le corps garde ses quatre cartes. Le choix suit r.MaterialQualityLevel, posé par BSSettingsSubsystem.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, "matieres", "matiere.hlsl"), encoding="utf-8") as _f:
    FONCTIONS = _f.read()

SLOTS = ("A", "B", "C")
# Valeurs neutres des paramètres vectoriels : (nom, défaut)
VECTEURS = [(slot + key, value) for slot in SLOTS for key, value in (
    ("Plan", (100.0, 0.0, 0.0)), ("Accord", (1.0, 1.0, 1.0)), ("Rug", (1.0, 0.0, 0.0)), ("Use", (0.0, 0.0, 0.0)),
    ("Nu", (0.0, 0.0, 0.0)), ("NuPbr", (0.5, 0.0, 0.0)))] + [
    ("CrasseTeinte", (1.0, 1.0, 1.0)), ("CouleTeinte", (0.0, 0.0, 0.0)), ("CouleReglage", (0.0, 0.0, 0.5)),
    ("PoudreTeinte", (0.0, 0.0, 0.0)), ("PoudreForce", (0.0, 0.0, 0.0)), ("MacroReglage", (100.0, 0.0, 2.5))]


def _code(body):
    return "struct FBSMatiere\n{\n" + FONCTIONS + "\n};\nFBSMatiere M;\n" + body


# L'emplacement dominant (1 pour lui, 0 pour les autres) et sa force : calculés une fois, lus par tous les autres nœuds
CHOIX = _code("return float4(M.BsUn(Zone), M.BsForce(Zone));")

# (bruit lent, dessus, détail visible à cette distance, part gardée)
BRUITS = _code("""
float force = Zone.w;
float pres = force > 0.0 ? M.BsPres(max(length(Qx), length(Qy)), Macro.z) : 0.0;
[branch] if (force <= 0.0 || (pres <= 0.0 && Pieces <= 0.0)) { return float4(0.5, 0.0, 0.0, 0.0); }
float bruit = Bruit.SampleGrad(BruitSampler, M.BsBruitUV(Q, Macro.x).xy, M.BsBruitUV(Qx, Macro.x).xy, M.BsBruitUV(Qy, Macro.x).xy).r;
return float4(bruit, M.BsDessus(normalize(Nr), bruit), pres, max(pres, Pieces));
""")

# Carte des pièces : pente (repère tangent) en xy, clair ou foncé en z, état en w ; tout à zéro sans carte.
# SampleGrad partout : Sample n'existe pas dans un shader de lancer de rayons, et le maître entier cesse de compiler (corps blancs)
PIECES = """
[branch] if (Force <= 0.0) { return float4(0.0, 0.0, 0.0, 0.0); }
return (Carte.SampleGrad(CarteSampler, UV, UVx, UVy) * 2.0 - 1.00392) * Force;
"""

# Pente (repère du modèle) en xyz, ton de la planche en w
_ENTREE = """
// De loin le détail ne se lit plus : aucune lecture de planche
float force = Zone.w * Bruits.z;
[branch] if (force <= 0.0) { return float4(0.0, 0.0, 0.0, 0.5); }
float3 plan = M.BsChoix(Zone.xyz, APlan, BPlan, CPlan);
"""
PLANCHES = _code(_ENTREE + """float3 P1, P2;
float w1;
M.BsPlans(Q, normalize(Nr), Bruits.x, plan.x, P1, P2, w1);
float3 dx = Qx / plan.x;
float3 dy = Qy / plan.x;
// Dérivées de la position de repos dans chaque plan : pas de trait de mip aux changements de plan
float2 dx1 = P1.z < 0.5 ? float2(dx.y, -dx.z) : (P1.z < 1.5 ? float2(dx.x, -dx.z) : dx.xy);
float2 dy1 = P1.z < 0.5 ? float2(dy.y, -dy.z) : (P1.z < 1.5 ? float2(dy.x, -dy.z) : dy.xy);
float2 dx2 = P2.z < 0.5 ? float2(dx.y, -dx.z) : (P2.z < 1.5 ? float2(dx.x, -dx.z) : dx.xy);
float2 dy2 = P2.z < 0.5 ? float2(dy.y, -dy.z) : (P2.z < 1.5 ? float2(dy.x, -dy.z) : dy.xy);
float3 t1 = 0.5;
float3 t2 = 0.5;
[branch] if (Zone.x > 0.5)
{
	t1 = PlancheA.SampleGrad(PlancheASampler, P1.xy, dx1, dy1).rgb;
	t2 = PlancheA.SampleGrad(PlancheASampler, P2.xy, dx2, dy2).rgb;
}
else if (Zone.y > 0.5)
{
	t1 = PlancheB.SampleGrad(PlancheBSampler, P1.xy, dx1, dy1).rgb;
	t2 = PlancheB.SampleGrad(PlancheBSampler, P2.xy, dx2, dy2).rgb;
}
else
{
	t1 = PlancheC.SampleGrad(PlancheCSampler, P1.xy, dx1, dy1).rgb;
	t2 = PlancheC.SampleGrad(PlancheCSampler, P2.xy, dx2, dy2).rgb;
}
float3 g = (M.BsPente(t1, P1.z) * w1 + M.BsPente(t2, P2.z) * (1.0 - w1)) * (plan.y * force);
return float4(g, lerp(0.5, lerp(t2.b, t1.b, w1), force));
""")
PLANCHES_SIMPLE = _code(_ENTREE + """float3 P1 = M.BsPlan(Q, normalize(Nr), Bruits.x, plan.x);
float3 dx = Qx / plan.x;
float3 dy = Qy / plan.x;
float2 dx1 = P1.z < 0.5 ? float2(dx.y, -dx.z) : (P1.z < 1.5 ? float2(dx.x, -dx.z) : dx.xy);
float2 dy1 = P1.z < 0.5 ? float2(dy.y, -dy.z) : (P1.z < 1.5 ? float2(dy.x, -dy.z) : dy.xy);
float3 t1 = 0.5;
[branch] if (Zone.x > 0.5) { t1 = PlancheA.SampleGrad(PlancheASampler, P1.xy, dx1, dy1).rgb; }
else if (Zone.y > 0.5) { t1 = PlancheB.SampleGrad(PlancheBSampler, P1.xy, dx1, dy1).rgb; }
else { t1 = PlancheC.SampleGrad(PlancheCSampler, P1.xy, dx1, dy1).rgb; }
return float4(M.BsPente(t1, P1.z) * (plan.y * force), lerp(0.5, t1.b, force));
""")

_USURE = """
float nu, crasse, filet, poudre;
M.BsUsure(Zone.w, Courbe, Planches.w, Bruits.x, ETAT, Bruits.y, M.BsChoix(Zone.xyz, AUse, BUse, CUse), COULE, POUDRE, Bruits.w, nu, crasse, filet, poudre);
return float4(nu, crasse, filet, poudre);
"""
USURE = _code(_USURE.replace("ETAT", "Piece.w").replace("COULE", "Coule.y").replace("POUDRE", "dot(Zone.xyz, Poudres)"))
USURE_SIMPLE = _code(_USURE.replace("ETAT", "0.0").replace("COULE", "0.0").replace("POUDRE", "0.0"))

_COULEUR = """
return M.BsCouleur(Base, Zone.w, Planches.w, Bruits.x, MOYEN, Bruits.w, Etat.x, Etat.y, Etat.z, Etat.w, M.BsChoix(Zone.xyz, AAccord, BAccord, CAccord),
	M.BsChoix(Zone.xyz, APlan, BPlan, CPlan).z, Macro.y, NU, Crasse, TEINTES);
"""
COULEUR = _code(_COULEUR.replace("MOYEN", "Piece.z").replace("TEINTES", "CouleT, PoudreT")
                .replace("NU", "M.BsDessous(M.BsChoix(Zone.xyz, ANu, BNu, CNu), PoudreT, Coule.x, Piece.w)"))
COULEUR_SIMPLE = _code(_COULEUR.replace("MOYEN", "0.0").replace("TEINTES", "Base, Base").replace("NU", "M.BsChoix(Zone.xyz, ANu, BNu, CNu)"))

RUG_METAL = _code("""
float r, m;
float3 nu = M.BsChoix(Zone.xyz, ANuPbr, BNuPbr, CNuPbr);
M.BsRugMetal(Rugosite, Metal, Zone.w, Planches.w, Etat.x, Etat.y, Etat.z, Etat.w, M.BsChoix(Zone.xyz, ARug, BRug, CRug), nu.z, nu, Coule.z, r, m);
return float2(r, m);
""")

# Gradient de surface : la pente connue dans la pose de repos suit la surface posée. N peut être retourné (double face) :
# R1, R2 et det changent de signe ensemble. Un filet comble le relief (film lisse).
PENTE = """
float3 R1 = cross(Py, N);
float3 R2 = cross(N, Px);
float det = dot(Px, R1);
float3 g = abs(det) > 1e-12 ? (dot(Planches.xyz, Qx) * R1 + dot(Planches.xyz, Qy) * R2) / det : float3(0.0, 0.0, 0.0);
return g * (1.0 - 0.6 * Etat.z);
"""
# Piece.xy : pente de la soudure ou de la plaque, dans le repère de la carte de normales du modèle
NORMALE = "return normalize(float3(Carte.xy / max(Carte.z, 0.05) - Pente.xy - Piece.xy, 1.0));"
NORMALE_SIMPLE = "return normalize(float3(Carte.xy / max(Carte.z, 0.05) - Pente.xy, 1.0));"


def brancher(o, mat, couleur, rugosite, metal, normale, complet=True):
    """Ajoute la matière de près après les réglages du jeu (teinte, usure) : (couleur, rugosité, métal, normale) à poser.
    complet : False pour l'ennemi ordinaire. o : aides de setup_materials.py (expr, scalar, vector, mul, custom, objet_texture, qualite, unreal, mel)."""
    unreal, mel = o.unreal, o.mel
    f2, f3, f4 = (getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT" + n) for n in "234")

    def relier(source, cible, pin="", sortie=""):
        if not mel.connect_material_expressions(source, sortie, cible, pin):
            raise RuntimeError("matière de près : {} non branché".format(pin or "nœud"))
        return cible

    def derivee(kind, source, y):
        return relier(source, o.expr(mat, getattr(unreal, "MaterialExpression" + kind), -2300, y))
    v = {name: o.vector(mat, name, unreal.LinearColor(d[0], d[1], d[2], 1.0), -2900, 2600 + 90 * i) for i, (name, d) in enumerate(VECTEURS)}
    # Position et normale avant l'animation, à la taille du jeu : le motif est collé au corps
    q = o.mul(mat, o.repos("PreSkinnedPosition", mat, -2900, 2000), o.scalar(mat, "MatiereEchelle", 1.0, -2900, 2150), -2500, 2000)
    nr = o.repos("PreSkinnedNormal", mat, -2900, 2250)
    p = o.expr(mat, unreal.MaterialExpressionWorldPosition, -2700, 2400,
               world_position_shader_offset=unreal.WorldPositionIncludedOffsets.WPT_CAMERA_RELATIVE)
    n = o.expr(mat, unreal.MaterialExpressionVertexNormalWS, -2700, 2500)
    # Dérivées par des nœuds, pas par ddx dans le HLSL : le moteur sait les remplacer hors du pixel shader
    qx, qy = derivee("DDX", q, 2000), derivee("DDY", q, 2080)
    px, py = derivee("DDX", p, 2400), derivee("DDY", p, 2480)
    masque = o.objet_masque(mat, "Matiere", -2500, 1700)
    zone = relier(masque, o.expr(mat, unreal.MaterialExpressionComponentMask, -2250, 1700, r=True, g=True, b=True, a=False), "", "RGBA")
    zone = o.custom(mat, "Matiere choix", CHOIX, [("Zone", zone)], f4, -2000, 1700)
    courbe = relier(masque, o.expr(mat, unreal.MaterialExpressionComponentMask, -2250, 1800, r=False, g=False, b=False, a=True), "", "RGBA")
    sources = [("Planche" + s, o.objet_texture(mat, "Planche" + s, -2500, 1100 + 150 * i)) for i, s in enumerate(SLOTS)]
    grain = o.objet_texture(mat, "Bruit", -2500, 950)
    pieces = o.scalar(mat, "PiecesForce", 0.0, -2900, 1500) if complet else o.expr(mat, unreal.MaterialExpressionConstant, -2900, 1500, r=0.0)

    def choix(*keys):
        return [(slot + key, v[slot + key]) for key in keys for slot in SLOTS]

    def calcul(plein, y):
        force = pieces if plein else o.expr(mat, unreal.MaterialExpressionConstant, -2300, y + 100, r=0.0)
        commun = [("Zone", zone)]
        bruits = o.custom(mat, "Matiere bruits", BRUITS, commun + [("Q", q), ("Nr", nr), ("Qx", qx), ("Qy", qy), ("Macro", v["MacroReglage"]),
                          ("Pieces", force), ("Bruit", grain)], f4, -1900, y)
        planches = o.custom(mat, "Matiere planches", PLANCHES if plein else PLANCHES_SIMPLE,
                            commun + [("Q", q), ("Nr", nr), ("Qx", qx), ("Qy", qy), ("Bruits", bruits)] + choix("Plan") + sources, f4, -1600, y)
        commun = commun + [("Planches", planches)]
        piece = []
        if plein:
            uv = o.expr(mat, unreal.MaterialExpressionTextureCoordinate, -2500, 1400)
            piece = [("Piece", o.custom(mat, "Matiere pieces", PIECES, [("Carte", o.objet_texture(mat, "Pieces", -2500, 800)), ("UV", uv), ("UVx", derivee("DDX", uv, 1400)),
                                        ("UVy", derivee("DDY", uv, 1480)), ("Force", force)],
                                        f4, -1900, y - 200))]
        etat = o.custom(mat, "Matiere usure", USURE if plein else USURE_SIMPLE, commun + [("Courbe", courbe), ("Bruits", bruits)]
                        + (piece + [("Coule", v["CouleReglage"]), ("Poudres", v["PoudreForce"])] if plein else []) + choix("Use"), f4, -1300, y)
        teinte = o.custom(mat, "Matiere couleur", COULEUR if plein else COULEUR_SIMPLE, commun + [("Base", couleur), ("Bruits", bruits), ("Etat", etat),
                          ("Macro", v["MacroReglage"]), ("Crasse", v["CrasseTeinte"])]
                          + (piece + [("CouleT", v["CouleTeinte"]), ("PoudreT", v["PoudreTeinte"]), ("Coule", v["CouleReglage"])] if plein else []) + choix("Accord", "Plan", "Nu"), f3, -1000, y)
        rm = o.custom(mat, "Matiere rugosite metal", RUG_METAL, commun + [("Rugosite", rugosite), ("Metal", metal), ("Etat", etat),
                      ("Coule", v["CouleReglage"])] + choix("Rug", "NuPbr"), f2, -1000, y + 200)
        pente = o.custom(mat, "Matiere pente", PENTE, [("Planches", planches), ("Qx", qx), ("Qy", qy), ("Px", px), ("Py", py), ("N", n), ("Etat", etat)],
                         f3, -1000, y + 400)
        local = relier(pente, o.expr(mat, unreal.MaterialExpressionTransform, -800, y + 400,
                       transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                       transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT))
        relief = o.custom(mat, "Matiere normale", NORMALE if plein else NORMALE_SIMPLE, [("Carte", normale), ("Pente", local)] + piece, f3, -600, y + 400)
        rug = relier(rm, o.expr(mat, unreal.MaterialExpressionComponentMask, -800, y + 200, r=True, g=False, b=False, a=False))
        met = relier(rm, o.expr(mat, unreal.MaterialExpressionComponentMask, -800, y + 280, r=False, g=True, b=False, a=False))
        return teinte, rug, met, relief
    leger = calcul(False, 3400)
    haut = calcul(True, 2000) if complet else leger
    return tuple(o.qualite(mat, {"Default": h, "Medium": m, "Low": b}, -300, 2000 + 120 * i)
                 for i, (h, m, b) in enumerate(zip(haut, leger, (couleur, rugosite, metal, normale))))
