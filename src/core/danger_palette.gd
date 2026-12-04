extends RefCounted
## Mode daltonien des codes danger (audit point 37, art bible § 4) : remplace les couleurs de danger (rouge corps à
## corps, vert acide tirs, orange feu, bleu foudre, violet Faille) par une palette lisible pour la vision choisie.
## Palettes dans les données : `feedback.json > colorblind` (couleurs de base, palettes par mode, tolérance).
## Le mode vient de `Settings.gameplay["colorblind_mode"]` ("none", "protanopia", "deuteranopia", "tritanopia").
##
## Visuel local uniquement : la couleur adaptée ne part jamais sur le réseau, chaque joueur voit sa palette.
## Une couleur qui n'est proche d'aucune couleur de danger (or, turquoise du Fantassin, blanc…) ne change pas.
##
## Exemple :
##   var c := DangerPalette.adapt(Color("#E0331F"))              # mode des options
##   var c2 := DangerPalette.adapt(Color("#E0331F"), "tritanopia") # mode forcé (tests, aperçus)
##   var c3 := DangerPalette.role_color("ranged", "protanopia")

const GameData := preload("res://src/core/game_data.gd")

const MODE_NONE := "none"
## Valeurs de `Settings.gameplay["colorblind_mode"]`, dans l'ordre de l'écran d'options
const MODES: Array[String] = ["none", "protanopia", "deuteranopia", "tritanopia"]
## Rôles de danger (clés de `colorblind > base` et de chaque palette)
const ROLES: Array[String] = ["melee", "ranged", "fire", "lightning", "rift"]
const DEFAULT_TOLERANCE := 0.25


## Réglages `feedback.json > colorblind` ({} si absents : aucune couleur ne change).
static func config() -> Dictionary:
	return GameData.get_domain("feedback").get("colorblind", {})


## Mode choisi dans les options ("none" hors jeu, sans l'autoload Settings, ou valeur inconnue).
static func current_mode() -> String:
	var loop := Engine.get_main_loop()
	if not (loop is SceneTree):
		return MODE_NONE
	var settings: Node = (loop as SceneTree).root.get_node_or_null(^"Settings")
	if settings == null:
		return MODE_NONE
	var mode := str((settings.get("gameplay") as Dictionary).get("colorblind_mode", MODE_NONE))
	return mode if MODES.has(mode) else MODE_NONE


## Rôle de danger d'une couleur : la couleur de base la plus proche (distance RVB) sous la tolérance, sinon "". Pure.
static func role_of(color: Color, cfg: Dictionary) -> String:
	var base: Dictionary = cfg.get("base", {})
	var best := ""
	var best_d := float(cfg.get("match_tolerance", DEFAULT_TOLERANCE))
	for role: String in base:
		var b := Color(str(base[role]))
		var d := Vector3(color.r - b.r, color.g - b.g, color.b - b.b).length()
		if d <= best_d:
			best_d = d
			best = role
	return best


## Couleur d'un rôle dans le mode donnée (mode "" = celui des options). Base si le mode n'a pas ce rôle.
static func role_color(role: String, mode: String = "", cfg: Dictionary = {}) -> Color:
	if cfg.is_empty():
		cfg = config()
	if mode == "":
		mode = current_mode()
	var palette: Dictionary = (cfg.get("palettes", {}) as Dictionary).get(mode, {})
	var hex := str(palette.get(role, (cfg.get("base", {}) as Dictionary).get(role, "#FFFFFF")))
	return Color(hex)


## Couleur adaptée au mode (alpha conservé). Mode "none", inconnu, ou couleur hors codes danger : inchangée.
static func adapt(color: Color, mode: String = "", cfg: Dictionary = {}) -> Color:
	if mode == "":
		mode = current_mode()
	if mode == MODE_NONE:
		return color
	if cfg.is_empty():
		cfg = config()
	var palette: Dictionary = (cfg.get("palettes", {}) as Dictionary).get(mode, {})
	if palette.is_empty():
		return color
	var role := role_of(color, cfg)
	if role == "" or not palette.has(role):
		return color
	var c := Color(str(palette[role]))
	return Color(c.r, c.g, c.b, color.a)
