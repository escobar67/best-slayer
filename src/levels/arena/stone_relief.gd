extends RefCounted
## Relief de la pierre taillée (rendu AAA, 2026-12-06) : pose les réglages `relief_*` de
## `assets/shaders/stone_relief.gdshaderinc` (biseau des arêtes, gondolage, grain, taches) sur un matériau de pierre
## procédural (`fonderie_floor`, `fonderie_stone`), depuis un bloc de données ; sans bloc, le matériau reste plat.
## Présentation seulement : aucune collision ni règle de jeu n'en dépend.
##
##   StoneRelief.apply(mat, GameData.get_domain("arena_fonderie").get("relief", {}).get("floor", {}))

## Bruit de valeur partagé (R, G, B = trois bruits indépendants), déjà utilisé par le sol de la Cour
const NOISE := preload("res://assets/textures/arena/macro.png")
## Clés du bloc de données → uniformes du shader
const KEYS := {
	"bevel_m": "relief_bevel_m", "bevel_strength": "relief_bevel_strength", "warp": "relief_warp_strength",
	"grain_m": "relief_grain_m", "grain_strength": "relief_grain_strength", "stain_m": "relief_stain_m",
	"stain_dark": "relief_stain_dark", "edge_wear": "relief_edge_wear",
}


## Pose le relief `cfg` sur `mat` (clés de `KEYS`, valeurs en mètres ou forces). Bloc vide : rien n'est posé.
## Renvoie le nombre de réglages posés (tests).
static func apply(mat: ShaderMaterial, cfg: Dictionary) -> int:
	if mat == null or cfg.is_empty():
		return 0
	mat.set_shader_parameter("relief_noise", NOISE)
	var n := 0
	for k: String in KEYS:
		if cfg.has(k):
			mat.set_shader_parameter(KEYS[k], float(cfg[k]))
			n += 1
	return n
