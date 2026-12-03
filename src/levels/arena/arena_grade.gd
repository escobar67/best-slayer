extends RefCounted
## Étalonnage commun des arènes (audit visuel du 2026-12-03, axe 1 : « les deux arènes semblent venir de deux jeux
## différents »). Une signature unique posée sur l'environnement de chaque arène, de jour comme de nuit : ombres
## froides tirées vers le bleu nuit et le cyan, hautes lumières chaudes tirées vers l'or (la palette de l'écran de
## préparation), grandes surfaces un peu désaturées ; de jour, brume et ciel teintés de bleu céleste.
## Présentation seulement (ADR-0005) : aucune règle ne lit ces valeurs. Réglages : `arena_grade.json > profiles`.
##
## La courbe de couleur est une table 1D (GradientTexture1D) : chaque canal est remappé seul, noir → `shadow`,
## gris moyen → `mid`, blanc → `highlight`. Coût : une lecture de texture dans le passage d'ajustements déjà actif.
##
## Exemple : `ArenaGrade.apply(env, "day")` à la fin de l'habillage d'une arène de jour.

const GameData := preload("res://src/core/game_data.gd")

## Profil par moment de la journée ({} si absent ou données non chargées).
static func profile(id: String) -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	return (GameData.get_domain("arena_grade").get("profiles", {}) as Dictionary).get(id, {})


## Table de couleur d'un profil : 3 arrêts (0, `mid_at`, 1). Pure, testable sans rendu.
static func curve(p: Dictionary) -> GradientTexture1D:
	var g := Gradient.new()
	g.offsets = PackedFloat32Array([0.0, clampf(float(p.get("mid_at", 0.5)), 0.05, 0.95), 1.0])
	g.colors = PackedColorArray([Color(str(p.get("shadow", "#000000"))), Color(str(p.get("mid", "#808080"))),
			Color(str(p.get("highlight", "#FFFFFF")))])
	var tex := GradientTexture1D.new()
	tex.gradient = g
	tex.width = 256
	return tex


## Pose l'étalonnage du profil `id` sur `env`. Sans profil, ne change rien. Les arènes rappellent cette fonction après
## chaque réglage vidéo qui réécrit leur environnement ; elle n'accumule rien (valeurs absolues, saturation bornée).
static func apply(env: Environment, id: String) -> void:
	var p := profile(id)
	if env == null or p.is_empty():
		return
	env.adjustment_enabled = true
	env.adjustment_color_correction = curve(p)
	if p.has("saturation_cap"):
		env.adjustment_saturation = minf(env.adjustment_saturation, float(p["saturation_cap"]))
	if p.has("fog_color"):
		env.fog_enabled = true
		env.fog_light_color = Color(str(p["fog_color"]))
	if p.has("fog_density_min"):
		env.fog_density = maxf(env.fog_density, float(p["fog_density_min"]))
	if p.has("fog_sky_affect"):
		env.fog_sky_affect = float(p["fog_sky_affect"])
	if p.has("fog_aerial_perspective"):
		env.fog_aerial_perspective = float(p["fog_aerial_perspective"])
	if p.has("vol_fog_albedo"):
		env.volumetric_fog_albedo = Color(str(p["vol_fog_albedo"]))
