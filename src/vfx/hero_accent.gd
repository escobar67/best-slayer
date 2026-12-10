extends Node3D
## Liseré d'accent des héros (audit AAA du 2026-12-09, constat 5 ; bible artistique § 5 « Accent de couleur par
## héros »). Une lumière de contre-jour à la couleur d'accent du héros est posée derrière lui, à l'opposé de la caméra
## de jeu, et n'éclaire QUE son modèle (calque de rendu propre au héros, `light_cull_mask`) : le bord de sa silhouette
## s'allume de sa couleur et le détache du fond sombre de l'arène, sans rien éclairer d'autre (ni sol, ni ennemis, ni
## décor : la règle « la lumière vient de ce qui se passe à l'écran » de `hero_light.gd` reste tenue).
## Présentation locale seulement (ADR-0005) : rien ici ne touche à la simulation, aux dégâts ni au réseau.
## Réglages : `feedback.json > hero_accent` (géométrie, énergie, calque) et, par héros, `heroes/<id>.json > look >
## accent` (couleur), `accent_energy` (multiplicateur). `enabled: false` ou une couleur absente = pas de lumière.
##   var accent := HeroAccent.install(player, model, hero.get("look", {}))

const GameData := preload("res://src/core/game_data.gd")

## Réglages fusionnés (`config`) de cette instance.
var cfg: Dictionary = {}
## Lumière de contre-jour (null si désactivée).
var light: OmniLight3D
var _hero: Node3D
var _camera: Camera3D


## Réglages communs `feedback.json > hero_accent` ; vide si les données ne sont pas chargées (pas de liseré).
static func shared_config() -> Dictionary:
	if GameData.get_state() == GameData.State.NOT_LOADED:
		return {}
	var c: Variant = GameData.get_domain("feedback").get("hero_accent", {})
	return c if c is Dictionary else {}


## Réglages d'un héros : `shared` (bloc commun), puis la couleur `accent` et le multiplicateur `accent_energy` de son
## bloc `look`. Les clés « _ » sont des notes. Pure.
##   config({"energy": 2.0}, {"accent": "#40F2D9", "accent_energy": 1.5}) → energy 3.0, color (0.25, 0.95, 0.85)
static func config(shared: Dictionary, look: Dictionary) -> Dictionary:
	var out := {}
	for key: String in shared:
		if not key.begins_with("_"):
			out[key] = shared[key]
	var hex := str(look.get("accent", ""))
	if not hex.is_empty() and Color.html_is_valid(hex):
		out["color"] = Color.html(hex)
	out["energy"] = float(out.get("energy", 0.0)) * float(look.get("accent_energy", 1.0))
	return out


## Vrai si le liseré doit être posé : activé, une couleur, une énergie positive. Pure.
static func active(c: Dictionary) -> bool:
	return bool(c.get("enabled", false)) and c.has("color") and float(c.get("energy", 0.0)) > 0.0


## Masque du calque de rendu propre aux héros (`layer`, de 1 à 20). Pure. `layer_mask({"layer": 12}) == 2048`.
static func layer_mask(c: Dictionary) -> int:
	return 1 << (clampi(int(c.get("layer", 12)), 1, 20) - 1)


## Position de la lumière : derrière le héros vu de la caméra (`back_m` m plus loin sur l'axe caméra → héros, à
## plat), `up_m` m au-dessus de ses pieds, `side_m` m sur le côté droit de l'écran. Pure.
##   light_position(Vector3.ZERO, Vector3(0, 3, 5), {"back_m": 1.0, "up_m": 2.0, "side_m": 0.0}) == Vector3(0, 2, -1)
static func light_position(hero_pos: Vector3, cam_pos: Vector3, c: Dictionary) -> Vector3:
	var away := hero_pos - cam_pos
	away.y = 0.0
	away = away.normalized() if away.length_squared() > 0.0001 else Vector3.FORWARD
	var right := away.cross(Vector3.UP).normalized()
	return hero_pos + away * float(c.get("back_m", 1.2)) + Vector3.UP * float(c.get("up_m", 2.0)) \
		+ right * float(c.get("side_m", 0.0))


## Pose le liseré sur le héros `hero` dont le modèle est `model`, d'après son bloc `look`. Renvoie le nœud ajouté, ou
## null si le liseré est coupé (données, couleur absente).
static func install(hero: Node3D, model: Node3D, look: Dictionary) -> Node3D:
	var c := config(shared_config(), look)
	if hero == null or model == null or not active(c):
		return null
	var node: Node3D = (load("res://src/vfx/hero_accent.gd") as GDScript).new()
	node.name = "HeroAccent"
	hero.add_child(node)
	node.call("setup", hero, model, c)
	return node


## Branche la lumière : calque du héros ajouté à tous les maillages de `model`, lumière qui ne voit que ce calque.
func setup(hero: Node3D, model: Node3D, c: Dictionary) -> void:
	cfg = c
	_hero = hero
	var mask := layer_mask(c)
	for mi in model.find_children("*", "VisualInstance3D", true, false):
		(mi as VisualInstance3D).layers |= mask
	light = OmniLight3D.new()
	light.name = "LumiereAccent"
	light.light_color = c.get("color", Color.WHITE)
	light.light_energy = float(c.get("energy", 0.0))
	light.light_specular = float(c.get("specular", 0.5))
	light.omni_range = float(c.get("range", 3.5))
	light.omni_attenuation = float(c.get("attenuation", 1.0))
	light.light_cull_mask = mask
	light.shadow_enabled = false
	# Le brouillard volumétrique ignore le masque de calques : sans ceci, la lumière allumerait un halo autour du héros
	light.light_volumetric_fog_energy = 0.0
	light.top_level = true
	add_child(light)
	_follow()


func _process(_delta: float) -> void:
	_follow()


func _follow() -> void:
	if light == null or _hero == null:
		return
	if _camera == null or not is_instance_valid(_camera) or not _camera.current:
		_camera = get_viewport().get_camera_3d() if is_inside_tree() else null
	if _camera == null:
		return
	light.global_position = light_position(_hero.global_position, _camera.global_position, cfg)
