"""Nœuds HLSL de la matière de près (V5, V12) dans le matériau maître des personnages (setup_materials.py > build_master).

Le calcul est dans matieres/matiere.hlsl ; ici, seulement les entrées, les lectures de planches et l'ordre des nœuds. Un modèle
sans masque (zones noires) garde exactement son rendu d'avant : tous les effets sont multipliés par la force de sa zone.
Coût par pixel d'un corps : 1 lecture de masque + 2 lectures de planche (plus les 4 cartes du modèle). Les six autres lectures
écrites sont dans des branches : la matière dominante et ses deux plans les plus en face suffisent.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
with open(os.path.join(HERE, "matieres", "matiere.hlsl"), encoding="utf-8") as _f:
    FONCTIONS = _f.read()

SLOTS = ("A", "B", "C")
# Valeurs neutres des paramètres vectoriels : (nom, défaut)
VECTEURS = [(slot + key, value) for slot in SLOTS for key, value in (
    ("Plan", (100.0, 0.0, 0.0)), ("Accord", (1.0, 1.0, 0.0)), ("Rug", (1.0, 0.0, 0.0)), ("Use", (0.0, 0.0, 0.0)),
    ("Nu", (0.0, 0.0, 0.0)), ("NuPbr", (0.5, 0.0, 0.0)))] + [
    ("CrasseTeinte", (1.0, 1.0, 1.0)), ("CouleTeinte", (0.0, 0.0, 0.0)), ("CouleReglage", (10.0, 0.0, 0.5)),
    ("PoudreTeinte", (0.0, 0.0, 0.0)), ("MacroReglage", (100.0, 0.0, 0.0))]


def _code(body):
    return "struct FBSMatiere\n{\n" + FONCTIONS + "\n};\nFBSMatiere M;\n" + body


BRUITS = _code("""
[branch] if (M.BsForce(Zone) <= 0.0) { return float4(0.5, 0.0, 0.0, 0.0); }
float macro, coule, dessus, pres;
M.BsBruits(Q, normalize(Nr), max(length(Qx), length(Qy)), Macro.x, Coule.x, macro, coule, dessus, pres);
return float4(macro, coule, dessus, pres);
""")

# Pente (repère du modèle) en xyz, ton de la planche en w
PLANCHES = _code("""
// De loin (plus de 2,5 cm par pixel) le détail ne se lit plus : la foule ne paie aucune lecture de planche
float force = M.BsForce(Zone) * Bruits.w;
[branch] if (force <= 0.0) { return float4(0.0, 0.0, 0.0, 0.5); }
float3 plan = M.BsChoix(Zone, APlan, BPlan, CPlan);
float3 P1, P2;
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
[branch] if (Zone.x >= Zone.y && Zone.x >= Zone.z)
{
	t1 = PlancheA.SampleGrad(PlancheASampler, P1.xy, dx1, dy1).rgb;
	t2 = PlancheA.SampleGrad(PlancheASampler, P2.xy, dx2, dy2).rgb;
}
else if (Zone.y >= Zone.z)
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

USURE = _code("""
float nu, crasse, filet, poudre;
M.BsUsure(Zone, Courbe, Planches.w, Bruits.x, Bruits.y, Bruits.z, M.BsChoix(Zone, AUse, BUse, CUse), Coule.y, Macro.z, nu, crasse, filet, poudre);
return float4(nu, crasse, filet, poudre);
""")

COULEUR = _code("""
return M.BsCouleur(Base, Zone, Planches.w, Bruits.x, Etat.x, Etat.y, Etat.z, Etat.w, M.BsChoix(Zone, AAccord, BAccord, CAccord),
	M.BsChoix(Zone, APlan, BPlan, CPlan).z, Macro.y, M.BsChoix(Zone, ANu, BNu, CNu), Crasse, CouleT, PoudreT);
""")

RUG_METAL = _code("""
float r, m;
M.BsRugMetal(Rugosite, Metal, Zone, Planches.w, Etat.x, Etat.y, Etat.z, Etat.w, M.BsChoix(Zone, ARug, BRug, CRug),
	M.BsChoix(Zone, AAccord, BAccord, CAccord).z, M.BsChoix(Zone, ANuPbr, BNuPbr, CNuPbr), Coule.z, r, m);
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
NORMALE = "return normalize(float3(Carte.xy / max(Carte.z, 0.05) - Pente.xy, 1.0));"


def brancher(o, mat, couleur, rugosite, metal, normale):
    """Ajoute la matière de près après les réglages du jeu (teinte, usure) : (couleur, rugosité, métal, normale) à poser.
    o : aides de setup_materials.py (expr, scalar, vector, mul, custom, objet_texture, unreal, mel)."""
    unreal, mel = o.unreal, o.mel
    f2, f3, f4 = (getattr(unreal.CustomMaterialOutputType, "CMOT_FLOAT" + n) for n in "234")

    def relier(source, cible, pin=""):
        if not mel.connect_material_expressions(source, "", cible, pin):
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
    zone = o.expr(mat, unreal.MaterialExpressionComponentMask, -2250, 1700, r=True, g=True, b=True, a=False)
    mel.connect_material_expressions(masque, "RGBA", zone, "")
    courbe = o.expr(mat, unreal.MaterialExpressionComponentMask, -2250, 1800, r=False, g=False, b=False, a=True)
    mel.connect_material_expressions(masque, "RGBA", courbe, "")

    def choix(key):
        return [(slot + key, v[slot + key]) for slot in SLOTS]
    bruits = o.custom(mat, "Matiere bruits", BRUITS, [("Zone", zone), ("Q", q), ("Nr", nr), ("Qx", qx), ("Qy", qy),
                      ("Macro", v["MacroReglage"]), ("Coule", v["CouleReglage"])], f4, -1900, 2000)
    planches = o.custom(mat, "Matiere planches", PLANCHES, [("Zone", zone), ("Q", q), ("Nr", nr), ("Qx", qx), ("Qy", qy), ("Bruits", bruits)]
                        + choix("Plan") + [("Planche" + s, o.objet_texture(mat, "Planche" + s, -2500, 1100 + 150 * i)) for i, s in enumerate(SLOTS)],
                        f4, -1600, 2000)
    etat = o.custom(mat, "Matiere usure", USURE, [("Zone", zone), ("Courbe", courbe), ("Planches", planches), ("Bruits", bruits),
                    ("Coule", v["CouleReglage"]), ("Macro", v["MacroReglage"])] + choix("Use"), f4, -1300, 2000)
    teinte = o.custom(mat, "Matiere couleur", COULEUR, [("Base", couleur), ("Zone", zone), ("Planches", planches), ("Bruits", bruits), ("Etat", etat),
                      ("Macro", v["MacroReglage"]), ("Crasse", v["CrasseTeinte"]), ("CouleT", v["CouleTeinte"]), ("PoudreT", v["PoudreTeinte"])]
                      + choix("Accord") + choix("Plan") + choix("Nu"), f3, -1000, 2000)
    rm = o.custom(mat, "Matiere rugosite metal", RUG_METAL, [("Rugosite", rugosite), ("Metal", metal), ("Zone", zone), ("Planches", planches),
                  ("Etat", etat), ("Coule", v["CouleReglage"])] + choix("Rug") + choix("Accord") + choix("NuPbr"), f2, -1000, 2200)
    pente = o.custom(mat, "Matiere pente", PENTE, [("Planches", planches), ("Qx", qx), ("Qy", qy), ("Px", px), ("Py", py), ("N", n), ("Etat", etat)],
                     f3, -1000, 2400)
    local = o.expr(mat, unreal.MaterialExpressionTransform, -800, 2400,
                   transform_source_type=unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_WORLD,
                   transform_type=unreal.MaterialVectorCoordTransform.TRANSFORM_TANGENT)
    relier(pente, local)
    relief = o.custom(mat, "Matiere normale", NORMALE, [("Carte", normale), ("Pente", local)], f3, -600, 2400)
    rug = relier(rm, o.expr(mat, unreal.MaterialExpressionComponentMask, -800, 2200, r=True, g=False, b=False, a=False))
    met = relier(rm, o.expr(mat, unreal.MaterialExpressionComponentMask, -800, 2280, r=False, g=True, b=False, a=False))
    return teinte, rug, met, relief
