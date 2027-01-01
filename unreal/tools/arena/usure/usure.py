"""Couche d'usure commune aux matières du décor : fissures, éclats, rouille qui perce, coulures, taches (Python de l'éditeur Unreal).

Quatre planches cuites par cuire_usure.py à partir de scans CC0, lues par HLSL :
  UsureRelief  RG = pente (DirectX), B = fissure (< 0,5) ou éclat (> 0,5)
  UsureTaches  R = coulures, G = rouille, B = taches
  UsureCasse   RG = pente, B = croûte partie (peau, puis fond), A = ton et ombre des bords (0,5 neutre)
  UsureGravats RG = pente, B = ton des gravats mis à nu (0,5 neutre)

Une matière appelle brancher() pour ses entrées, met HLSL en tête de son code, puis se sert des fonctions :
  usure.lire(...)  relief et masques d'un endroit ; `zone` (0..1) dit combien l'endroit est abîmé. Elle sert de seuil : au bord d'une
  zone, les fissures fines disparaissent les premières, puis les grandes se resserrent. Aucune frontière ne se voit.
  usure.casser(...)  plaques parties, gravats au fond, plaques voisines basculées : le vrai relief, lu à dix mètres

En qualité basse (r.MaterialQualityLevel 0), UsureOn vaut 0 : le compilateur retire toute la couche.
"""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
SOURCES = os.path.normpath(os.path.join(HERE, "..", "..", "..", "BestSlayer", "SourceAssets", "Usure"))
TEX_ROOT = "/Game/BestSlayer/Textures/usure"
PLANCHES = {"UsureRelief": "relief", "UsureTaches": "taches", "UsureCasse": "casse", "UsureGravats": "gravats"}

HLSL = """
#define US_RELIEF(q) Texture2DSample(UsureRelief, UsureReliefSampler, q).rgb
#define US_TACHES(q) Texture2DSample(UsureTaches, UsureTachesSampler, q).rgb
#define US_CASSE(q) Texture2DSample(UsureCasse, UsureCasseSampler, q).rgba
#define US_GRAVATS(q) Texture2DSample(UsureGravats, UsureGravatsSampler, q).rgb
struct FUsure
{
    // x : fissure, y : éclat, zw : pente à ajouter à la normale (repère des uv, comme une carte de relief importée)
    float4 lire(float3 s, float zone)
    {
        float creux = saturate(1.0 - 2.0 * s.b);
        float bord = max(1.0 - zone, 0.3);   // sous 0,3 : la crasse déposée autour, qui assombrit sans fendre
        float fissure = max(smoothstep(bord, bord + 0.30, creux), min(creux, 0.3) * 1.1 * smoothstep(0.0, 0.5, zone));
        float eclat = smoothstep(1.15 - zone, 1.30 - zone, saturate(2.0 * s.b - 1.0));   // la pierre fend avant de sauter
        return float4(fissure, eclat, (s.rg * 2.0 - 1.0) * smoothstep(0.0, 0.45, zone));
    }
    // x : fond de gravats, y : ton à multiplier, zw : pente. `c`, `g` : planches casse et gravats
    float4 casser(float4 c, float3 g, float zone)
    {
        float k = smoothstep(0.25, 0.55, zone);
        float fond = smoothstep(0.50, 0.80, c.b) * k;
        float ton = lerp(1.0, 2.0 * c.a, k) * lerp(1.0, 0.25 + 1.3 * g.b, fond) * (1.0 + 0.16 * k * smoothstep(0.15, 0.38, c.b) * (1.0 - fond));
        // pierre restée en place : la même lecture, très adoucie, donne une taille irrégulière ; aucune surface n'est lisse de près
        ton *= 1.0 + 0.24 * (2.0 * g.b - 1.0) * (1.0 - fond);
        return float4(fond, ton, (c.rg * 2.0 - 1.0) * k + (g.rg * 2.0 - 1.0) * lerp(0.16, 1.0, fond));
    }
    // arête ébréchée le long d'une fissure ou d'un éclat : la pierre y est à nu, plus claire
    float bord(float4 u) { return smoothstep(0.12, 0.45, length(u.zw)) * (1.0 - u.x) * (1.0 - 0.6 * u.y); }
    // nappes lentes sans texture, 0 à 1 : où le décor a souffert
    float lent(float3 p) { return 0.5 + 0.25 * sin(p.x * 1.7 + 1.3 * sin(p.y * 1.1 + p.z * 0.9)) + 0.25 * sin(p.z * 1.9 + 1.4 * sin(p.x * 1.3 - p.y * 0.7) + 2.1); }
};
FUsure usure;
"""

# Matières en repère G (est, haut, sud, en mètres ; Cour et Radôme) : col, tex_r, tilt et metal existent déjà. La face dominante choisit la
# projection : une seule lecture, et la couture tombe sur une arête.
PROJ = """
    float3 us_a = abs(N);
    bool us_sol = us_a.y >= max(us_a.x, us_a.z);
    bool us_est = us_a.x >= us_a.z;
    float2 us_q = us_sol ? G.xz : (us_est ? float2(G.z, -G.y) : float2(G.x, -G.y));
    float us_gris = dot(col, float3(0.2126, 0.7152, 0.0722));
"""


# Les gravats suivent leur propre échelle (un motif tous les 2,4 m) : des cailloux de 3 à 30 cm
CASSER = """
    float4 us_k = usure.casser(US_CASSE(us_q * {lire:.5f} + {graine}), US_GRAVATS(us_q * 0.42), saturate({casse}));
    col = lerp(col, (0.6 * us_gris + 0.4 * col) * {fond}, us_k.x) * us_k.y;
    us_fente = max(us_fente, us_k.x);
    us.zw = us.zw * (1.0 - us_k.x) + us_k.zw * {relief};
"""


def pierre(zone, par_m=0.4, frais=1.45, creux=0.85, pente=1.0, coulures=0.8, taches=0.35, graine="0.0", ton="float3(0.36, 0.33, 0.30)",
           casse=None, casse_m=12.0, fond=0.80, relief=1.0, casse_graine=None):
    """Pierre, béton, bitume : fissures, éclats plus clairs, coulures des murs, taches du sol. `zone`, `graine` : expressions HLSL.
    `casse` : zone (HLSL) des plaques parties, None = aucune ; `casse_m` : côté de la planche en mètres ; `fond` : clarté des gravats (nombre ou float3) ; `relief` : force de leur pente ;
    `casse_graine` : décalage de la planche, pour choisir où tombent les trous (au hub : de part et d'autre de l'allée)."""
    return """
float us_fente = 0.0;   // pour ce qui se peint par-dessus : la peinture part avec la pierre
if (UsureOn > 0.5)
{""" + PROJ + """
    float4 us = usure.lire(US_RELIEF(us_q * {par_m} + {graine}), saturate({zone}));
    float3 us_t = US_TACHES(us_sol ? us_q * 0.14 : us_q * float2(0.24, 0.17));
    float us_plage = usure.lent(G * 0.23 + 4.0);
    if (!us_sol) us_t.r = max(us_t.r * smoothstep(0.35, 0.70, us_plage), 0.85 * US_TACHES(us_q * float2(0.085, 0.060) + 0.37).r);   // grandes coulures, lues de loin
    // au sol : plaques grasses, plus sombres et plus lisses ; plages poudreuses, plus claires et mates
    float us_gras = us_sol ? smoothstep(0.50, 0.75, us_t.b) * smoothstep(0.45, 0.65, us_plage) : 0.0;
    float us_sec = us_sol ? smoothstep(0.44, 0.20, us_t.b) * smoothstep(0.55, 0.35, us_plage) : 0.0;
    tex_r = saturate(tex_r - 0.14 * us_gras + 0.10 * us_sec);
    col *= us_sol ? (1.0 - {taches} * us_gras) * (1.0 + 0.8 * {taches} * us_sec).xxx
        : lerp(float3(1.0, 1.0, 1.0), {ton}, saturate(us_t.r * {coulures}));
    col = lerp(col, (0.5 * us_gris + 0.5 * col) * {frais}, us.y);
    col = lerp(col, (0.5 * us_gris + 0.5 * col) * 1.45, 0.75 * usure.bord(us));
    col *= 1.0 - {creux} * us.x;
    us_fente = max(us.x, us.y);
{casser}    tex_r = lerp(tex_r, 0.93, us_fente);
    tilt += (us_sol ? float3(us.z, 0.0, us.w) : (us_est ? float3(0.0, -us.w, us.z) : float3(us.z, -us.w, 0.0))) * {pente};
}}
""".format(zone=zone, par_m=par_m, frais=frais, creux=creux, pente=pente, coulures=coulures, taches=taches, graine=graine, ton=ton, casser="" if casse is None else CASSER.format(
    casse=casse, lire=1.0 / casse_m, graine=casse_graine or graine, fond=fond, relief=relief))


def fer(zone, valeur=1.0, coulures=0.6, graine="0.0"):
    """Métal : la rouille perce par écailles puis coule. Sombre et peu saturée : l'orange reste au feu qui blesse."""
    return """
if (UsureOn > 0.5)
{""" + PROJ + """
    float us_z = saturate({zone});
    float us_r = smoothstep(1.0 - us_z, 1.25 - us_z, US_TACHES(us_q * 0.62 + {graine}).g);
    float us_c = us_sol ? 0.0 : US_TACHES(us_q * float2(0.45, 0.30) + 0.3).r * smoothstep(0.35, 0.70, usure.lent(G * 0.31 + 2.0)) * {coulures};
    col *= lerp(float3(1.0, 1.0, 1.0), float3(0.50, 0.36, 0.28), us_c);
    col = lerp(col, float3(0.68, 0.41, 0.27) * (0.35 * us_gris + 0.035) * {valeur}, us_r);
    tex_r = lerp(tex_r, 0.95, us_r);
    metal *= 1.0 - us_r;
}}
""".format(zone=zone, valeur=valeur, coulures=coulures, graine=graine)


def en_uv(code):
    """Même usure pour une matière à UV en mètres (`Uv`, v vers le bas) et à normale tangente : la pente se lit dans le repère des UV."""
    a, b = code.index("    bool us_est"), code.index("    float us_gris")
    code = code[:a] + "    float2 us_q = Uv;\n" + code[b:]
    a = code.find("    tilt += ")
    return code if a < 0 else code[:a] + "    tilt += float3(us.z, us.w, 0.0)" + code[code.index(") * ", a) + 1:]


# M_ArenaPBR (Fonderie et hub) : Abime.x = pierre abîmée, Abime.y = métal rouillé ; Base, Rgh, Met, Uv, Pos, VN en entrée
ARENA_PBR = HLSL + """
float3 G = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
float3 N = float3(VN.y, VN.z, -VN.x);
float3 col = Base;
float tex_r = Rgh;
float metal = Met;
float3 tilt = float3(0.0, 0.0, 0.0);
if (Abime.x > 0.0)
{
""" + en_uv(pierre("Abime.x * (0.45 + smoothstep(0.30, 0.60, usure.lent(G * 0.75)))", 0.19, 1.55, 0.82, 1.4, 1.1, 0.6,
                      casse="Abime.x * (0.10 + 0.90 * smoothstep(0.42, 0.66, usure.lent(G * 0.40 + 5.0)))", casse_m=9.0)) + """
    // pied des murs : boue et humidité remontées, bord irrégulier ; le mur tient au sol au lieu de flotter
    if (abs(N.y) < 0.7) col *= lerp(float3(0.50, 0.49, 0.44), float3(1.0, 1.0, 1.0), smoothstep(0.0, 1.0, G.y + 0.7 * (usure.lent(G * 1.9) - 0.5)));
}
if (Abime.y > 0.0)
{
""" + en_uv(fer("Abime.y * (0.25 + 0.75 * smoothstep(0.35, 0.65, usure.lent(G * 1.1)))")) + """
}
"""

# M_ArenaFloor : col, rough et tilt (axes d'Unreal) existent déjà, p = position au sol
ARENA_SOL = """
{
    float3 G = float3(Pos.y, Pos.z, -Pos.x) * 0.01;
    float3 N = float3(0.0, 1.0, 0.0);
    float tex_r = rough;
    float3 dalle = tilt;
    tilt = float3(0.0, 0.0, 0.0);
""" + pierre("0.42 + smoothstep(0.28, 0.56, usure.lent(G * 0.50 + 1.7))", 0.17, 1.60, 0.86, 1.4, 0.0, 0.65,
             casse="0.22 + 0.78 * smoothstep(2.0, 5.5, length(G.xz)) * smoothstep(0.30, 0.52, usure.lent(G * 0.33 + 2.6))", casse_m=9.0, fond=0.60, relief=1.5, casse_graine="float2(0.60, 0.21)") + """
    rough = tex_r;
    tilt = dalle + float3(-tilt.z, tilt.x, tilt.y);
}
"""


def textures(unreal, report):
    """Importe les deux planches une fois : {nom d'entrée: texture}."""
    tools, eal, out = unreal.AssetToolsHelpers.get_asset_tools(), unreal.EditorAssetLibrary, {}
    for pin, name in PLANCHES.items():
        path = "{}/{}".format(TEX_ROOT, name)
        if path not in report["textures"]:
            task = unreal.AssetImportTask()
            for key, value in (("filename", os.path.join(SOURCES, name + ".png")), ("destination_path", TEX_ROOT), ("destination_name", name),
                               ("automated", True), ("replace_existing", True), ("save", False)):
                task.set_editor_property(key, value)
            tools.import_asset_tasks([task])
            tex = unreal.load_asset(path)
            if tex is None:
                report["errors"].append("import en échec : planche d'usure " + name)
                continue
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_BC7)   # trois masques indépendants : BC1 les mélangerait
            eal.save_loaded_asset(tex)
            report["textures"].append(path)
        out[pin] = unreal.load_asset(path)
    return out


def noeuds(unreal, mat, report, x=-1600, y=1600):
    """Entrées de la couche d'usure pour un nœud HLSL : [(nom, expression, sortie)]."""
    mel, out = unreal.MaterialEditingLibrary, []
    for i, (pin, tex) in enumerate(textures(unreal, report).items()):
        e = mel.create_material_expression(mat, unreal.MaterialExpressionTextureObjectParameter, x, y + 200 * i)
        for key, value in (("parameter_name", pin), ("texture", tex), ("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_COLOR)):
            e.set_editor_property(key, value)
        out.append((pin, e, ""))
    switch = mel.create_material_expression(mat, unreal.MaterialExpressionQualitySwitch, x, y + 400)
    for i, (level, value) in enumerate((("Default", 1.0), ("Low", 0.0))):
        c = mel.create_material_expression(mat, unreal.MaterialExpressionConstant, x - 200, y + 400 + 80 * i)
        c.set_editor_property("r", value)
        if not mel.connect_material_expressions(c, "", switch, level):
            report["errors"].append("couche d'usure : niveau de qualité {} non branché".format(level))
    out.append(("UsureOn", switch, ""))
    return out
