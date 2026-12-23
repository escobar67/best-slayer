"""Réglages PBR d'un emplacement de matériau, comme le jeu Godot les pose (src/core/painted_look.gd > stylize_material).

Python pur (sans Unreal) : setup_materials.py s'en sert dans l'éditeur, le module cloud « modeles » le teste.

Règles de Godot reprises telles quelles :
- matière « cuite » (le GLB du JEU porte une carte rugosité/métal) : la carte telle quelle × roughness_scale /
  metallic_scale du look ; reflet = specular du look (0,5 par défaut). Seul écart : voir surface_scalars.
- matière « peinte » (le jeu n'a que la couleur) : rugosité = materials.roughness, sinon max(GLB, 0,75) ; métal =
  materials.metallic, sinon min(GLB, 0,15) ; reflet = materials.specular, sinon 0,3.
- `materials` : clés communes, remplacées par `surfaces > <nom du matériau>` (material_settings). Une surface qui ne
  porte pas le nom d'un matériau du GLB ne s'applique à rien (Contremaître : « contremaitre_peint » ne vise que
  l'ancien GLB riggé ; le robot Tripo garde ses cartes).
Usure (`wear`, matière peinte seulement) : bruit 3D du maître (salissure, rugosité), au lieu des textures de Godot.
Relief cuit pour Unreal seul (models.json > relief, bake_relief.py) : la carte porte le grain et l'usure des arêtes ;
la rugosité visée par Godot devient son facteur (carte ÷ relief.roughness × cible), le métal visé un plancher.
"""

ROUGHNESS_MIN = 0.75
METALLIC_MAX = 0.15
SPECULAR = 0.3
PBR_SPECULAR = 0.5


def _clamp01(value):
    return max(0.0, min(1.0, float(value)))


def material_settings(block, mat_name):
    """painted_look.gd > material_settings : clés communes du bloc, puis surfaces > mat_name. « _ » = notes."""
    out = {k: v for k, v in (block or {}).items() if k != "surfaces" and not k.startswith("_")}
    own = ((block or {}).get("surfaces") or {}).get(mat_name) or {}
    out.update({k: v for k, v in own.items() if not k.startswith("_")})
    return out


def wear_scalars(wear):
    """painted_look.gd > apply_wear (matière peinte seulement) : Grime (assombrissement max), WearRoughnessMin (rugosité ×
    [min, 1]), WearScale (répétitions par cm = grime_scale par mètre / 100). {} = aucune usure.
        wear_scalars({"grime": 0.15, "grime_scale": 1.5})["WearScale"] == 0.015
    """
    if not wear:
        return {"Grime": 0.0, "WearRoughnessMin": 1.0, "WearScale": 0.015}
    return {"Grime": _clamp01(wear.get("grime", 0.0)), "WearRoughnessMin": _clamp01(wear.get("roughness_min", 0.6)),
            "WearScale": float(wear.get("grime_scale", 1.5)) / 100.0}


def surface_scalars(look, glb_mat, relief=None, game_scalars=None):
    """Paramètres du maître (RoughnessFactor/Scale/Min, MetallicFactor/Scale/Min, Specular) pour un emplacement.

    look : réglages du modèle (materials, specular, roughness_scale, metallic_scale) ; glb_mat : glb_materials.read_materials
    (ou None) ; relief : models.json > relief si les cartes rugosité/métal du GLB ont été ajoutées pour Unreal seul ;
    game_scalars : facteurs du même matériau dans le GLB du jeu (glb_add_relief remet la rugosité du GLB préparé à 1).
        surface_scalars({"specular": 0.3}, {"name": "m", "textures": {"MetallicRoughness": "rm"}, "scalars": {}})["Specular"] == 0.3
    """
    glb_mat = glb_mat or {"name": "", "textures": {}, "scalars": {}}
    if look.get("raw"):
        # Accessoire montré tel quel par le jeu (look « aucun ») : valeurs du GLB, reflet standard de Godot
        scalars = glb_mat.get("scalars", {})
        return {"RoughnessFactor": float(scalars.get("roughnessfactor", 1.0)), "RoughnessScale": 1.0, "RoughnessMin": 0.0,
                "MetallicFactor": float(scalars.get("metallicfactor", 1.0)), "MetallicScale": 1.0, "MetallicMin": 0.0,
                "Specular": PBR_SPECULAR, "baked": "MetallicRoughness" in glb_mat.get("textures", {}), **wear_scalars({})}
    block = look.get("materials") or {}
    pbr = material_settings(block, glb_mat.get("name", "")) if block else {}
    has_map = "MetallicRoughness" in glb_mat.get("textures", {})
    if has_map and not relief:
        # Écart voulu avec Godot : un bloc qui vise CE matériau (clés communes ou surface du même nom) garde sa rugosité
        # (facteur de la carte) et son reflet. Godot les ignore sur une carte cuite, mais le Grand Recycleur « fer mat et
        # sali » (retour de Juan David, 2026-12-10) est réglé par ce bloc.
        return {"RoughnessFactor": _clamp01(pbr.get("roughness", 1.0)), "RoughnessScale": _clamp01(look.get("roughness_scale", 1.0)),
                "RoughnessMin": 0.0, "MetallicFactor": 1.0, "MetallicScale": _clamp01(look.get("metallic_scale", 1.0)), "MetallicMin": 0.0,
                "Specular": _clamp01(pbr.get("specular", look.get("specular", PBR_SPECULAR))), "baked": True, **wear_scalars({})}
    scalars = game_scalars or glb_mat.get("scalars", {})
    if "roughness" in pbr:
        rough = _clamp01(pbr["roughness"])
    else:
        rough = max(float(scalars.get("roughnessfactor", 1.0)), ROUGHNESS_MIN)
    if "metallic" in pbr:
        metal = _clamp01(pbr["metallic"])
    else:
        metal = min(float(scalars.get("metallicfactor", 1.0)), METALLIC_MAX)
    spec = _clamp01(pbr["specular"]) if "specular" in pbr else SPECULAR
    out = {"RoughnessScale": 1.0, "MetallicScale": 1.0, "Specular": spec, "baked": False}
    out.update(wear_scalars(pbr.get("wear") or {}))
    if has_map:
        # Carte du relief : vert = rugosité autour de relief.roughness (arêtes usées plus lisses), bleu = métal des arêtes.
        out.update({"RoughnessFactor": rough / max(float(relief.get("roughness", rough)), 0.05), "RoughnessMin": 0.0,
                    "MetallicFactor": 1.0, "MetallicMin": metal})
    else:
        # Pas de carte : le blanc par défaut du maître, donc le facteur EST la valeur.
        out.update({"RoughnessFactor": rough, "RoughnessMin": 0.0, "MetallicFactor": metal, "MetallicMin": 0.0})
    return out
