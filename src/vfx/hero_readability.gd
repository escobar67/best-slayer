extends Node
## Voir son héros dans la mêlée (chantier lisibilité du 2026-11-23, audit du 2026-11-21 : « le héros disparaît dans la
## mêlée », lisibilité 1,5/5). Enfant du héros LOCAL (posé par player.gd), présentation seulement (ADR-0005) : ne lit
## que des positions, n'écrit jamais dans la simulation, ne tire aucun hasard.
##   1. Contour et silhouette : le héros local est cerné de sa couleur de joueur (blanc cassé en solo) et reste visible
##      en silhouette quand un ennemi ou le décor le cache (`PlayerOutline`, passe `hero_xray.gdshader`).
##   2. Caméra : quand des ennemis se pressent autour du héros, le bras recule et monte un peu (`crowd_weight`),
##      puis revient lentement quand la mêlée se desserre.
##   3. Barres de vie : une barre d'ennemi posée sur le héros à l'écran s'efface presque (`health_bar_3d.set_occluding`).
##   4. Occlusion (audit visuel du 2026-12-03) : ennemis translucides et décor percé quand ils sont entre la caméra et
##      le héros (`hero_occlusion.gd`, `hero_readability.occlusion`).
## Les chiffres de dégâts évitent le héros dans `FeedbackService.number` (`NumberLayout`, via `hero_screen_rect`).
## Tout se règle dans `feedback.json > hero_readability` ; `enabled: false` rend l'ancien comportement.
##
## Exemple : `HeroReadability.crowd_weight(heros, positions, 4.0, 2.0, 6.0)` -> 0 à 1.

const GameData := preload("res://src/core/game_data.gd")
const PlayerColors := preload("res://src/core/player_colors.gd")
const HeroOcclusion := preload("res://src/vfx/hero_occlusion.gd")

## Méta posée sur un héros cerné de la couleur de son emplacement (aussi par le HUD des alliés en coop).
const OUTLINE_META := &"outline_slot"
## Méta : ce contour a été posé par les aides de lisibilité (à retirer si on les coupe).
const OWN_OUTLINE_META := &"outline_by_readability"
## Scan des ennemis et des barres tous les N images (10 Hz à 60 fps) ; les barres lissent leur effacement elles-mêmes.
const SCAN_EVERY := 6

var _hero: Node3D
var _cfg := {}
var _active := false
var _frame := 0
var _crowd := 0.0
var _crowd_target := 0.0
## Temps (s) passé par la foule sous le recul courant : le retour attend `hold_s` (pas de « pompe »).
var _crowd_below_s := 0.0
## Tampons réutilisés (aucune allocation par image)
var _positions := PackedVector3Array()
var _bars: Array[Node3D] = []
## Ennemis translucides et trou de décor devant le héros (audit visuel du 2026-12-03, axe 5).
var occlusion := HeroOcclusion.new()
var _hero_rect := Rect2()
## Position du héros au dernier scan (un dash relance le scan aussitôt, voir `needs_scan`).
var _last_scan_pos := Vector3(INF, INF, INF)


## Réglages actifs (`feedback.json > hero_readability`), lus via l'autoload Feedback quand il existe (une capture
## « avant » peut les couper en mémoire), sinon dans les données.
static func config(tree: SceneTree = null) -> Dictionary:
	var fb: Node = tree.root.get_node_or_null("Feedback") if tree != null else null
	var all: Dictionary = fb.get("cfg") if fb != null and fb.get("cfg") is Dictionary else GameData.get_domain("feedback")
	var c: Variant = all.get("hero_readability", {})
	return c if c is Dictionary else {}


## Vrai si les aides de lisibilité sont actives.
static func enabled(tree: SceneTree = null) -> bool:
	return bool(config(tree).get("enabled", false))


## Pression de la foule autour de `hero` (0 à 1) : chaque ennemi compte d'autant plus qu'il est près (1 au contact,
## 0 à `radius` m) ; la somme passe de 0 à 1 entre `start` et `full`. Pure.
static func crowd_weight(hero: Vector3, enemies: PackedVector3Array, radius: float, start: float, full: float) -> float:
	if radius <= 0.0 or full <= start:
		return 0.0
	var score := 0.0
	for p in enemies:
		var d := Vector2(p.x - hero.x, p.z - hero.z).length()
		if d < radius:
			score += 1.0 - d / radius
	return clampf((score - start) / (full - start), 0.0, 1.0)


## Rapproche `current` de `target` : vite quand la foule se resserre (`rise_k`), lentement quand elle se desserre
## (`fall_k`) pour que la caméra ne « pompe » pas. Pure, indépendante de la cadence d'image.
static func smooth(current: float, target: float, rise_k: float, fall_k: float, delta: float) -> float:
	var k := rise_k if target > current else fall_k
	return lerpf(current, target, 1.0 - exp(-k * delta))


## Un pas du recul de caméra en mêlée (audit AAA 2026-12-09, constat 3b) : la caméra recule vite (`rise_k`) dès que la
## foule se resserre ; quand elle se desserre, elle attend `hold_s` secondes (compteur `below_s`, remis à 0 dès que la
## foule remonte) puis revient lentement (`fall_k`). Une foule qui « bat » (ennemi qui entre et sort du rayon, mort,
## recul d'un coup) ne fait donc pas pomper le bras. Renvoie `Vector2(recul, below_s)`. Pure, indépendante de la cadence.
## Exemple : `crowd_step(0.2, 1.0, 0.0, 6.0, 0.8, 0.5, 1.0 / 60.0)` -> `Vector2(0.278…, 0.0)`.
static func crowd_step(current: float, target: float, below_s: float, rise_k: float, fall_k: float, hold_s: float,
		delta: float) -> Vector2:
	if target >= current:
		return Vector2(smooth(current, target, rise_k, fall_k, delta), 0.0)
	below_s += delta
	if below_s < hold_s:
		return Vector2(current, below_s)
	return Vector2(smooth(current, target, rise_k, fall_k, delta), below_s)


## Vrai s'il faut scanner les ennemis à cette image : toutes les `every` images, ou tout de suite quand le héros a
## parcouru plus de `move_m` m depuis le dernier scan (audit AAA 2026-12-09, constat 3c : après un dash dans un groupe,
## l'ennemi passé devant lui restait opaque jusqu'au scan suivant, jusqu'à 0,2 s ; mesuré visible 28 %). `move_m` ≤ 0
## coupe la relance. Pure. Exemple : `needs_scan(7, 6, Vector3.ZERO, Vector3(2, 0, 0), 0.75)` -> vrai.
static func needs_scan(frame: int, every: int, last_pos: Vector3, pos: Vector3, move_m: float) -> bool:
	if every <= 1 or frame % every == 0:
		return true
	return move_m > 0.0 and last_pos.distance_squared_to(pos) > move_m * move_m


## Rectangle (px) du héros à l'écran : des pieds au sommet de la tête (`height` m), largeur `width` m. Vide si le héros
## est derrière la caméra.
## Un héros mort (corps caché) n'occupe rien.
static func hero_screen_rect(cam: Camera3D, hero: Node3D, height := 1.9, width := 0.9) -> Rect2:
	if cam == null or hero == null or hero.get("_dead") == true or cam.is_position_behind(hero.global_position + Vector3.UP):
		return Rect2()
	var feet := cam.unproject_position(hero.global_position)
	var head := cam.unproject_position(hero.global_position + Vector3.UP * height)
	var w := width * pixels_per_meter(cam, hero.global_position + Vector3.UP)
	return Rect2(Vector2(feet.x - w * 0.5, head.y), Vector2(w, maxf(feet.y - head.y, 1.0)))


## Pixels par mètre à la profondeur de `at` (caméra en perspective).
static func pixels_per_meter(cam: Camera3D, at: Vector3) -> float:
	var d := maxf(-(cam.global_transform.affine_inverse() * at).z, 0.1)
	return float(cam.get_viewport().get_visible_rect().size.y) / (2.0 * tan(deg_to_rad(cam.fov) * 0.5) * d)


func setup(hero: Node3D) -> void:
	_hero = hero


func _ready() -> void:
	if _hero == null:
		_hero = get_parent() as Node3D


## Héros retiré (fin de partie, changement de scène) : ennemis opaques et trou fermé.
func _exit_tree() -> void:
	occlusion.release()


func _process(delta: float) -> void:
	if _hero == null:
		return
	if _frame % SCAN_EVERY == 0:
		_cfg = config(get_tree())
		var on := bool(_cfg.get("enabled", false))
		if on != _active:
			_active = on
			if not on:
				_release()
		if _active:
			_outline_hero()
	_frame += 1
	if not _active:
		return
	var cam := _hero.get("camera") as Camera3D
	if cam == null or not cam.current:
		_release_view()
		return
	if needs_scan(_frame - 1, SCAN_EVERY, _last_scan_pos, _hero.global_position, float(_cfg.get("rescan_move_m", 0.0))):
		_scan(cam)
		_last_scan_pos = _hero.global_position
	_tick_occlusion(cam, delta)
	var c: Dictionary = _cfg.get("camera_crowd", {})
	var step := crowd_step(_crowd, _crowd_target, _crowd_below_s, float(c.get("rise_k", 2.5)),
		float(c.get("fall_k", 0.8)), float(c.get("hold_s", 0.0)), delta)
	_crowd = step.x
	_crowd_below_s = step.y
	if _hero.has_method("set_camera_assist"):
		_hero.call("set_camera_assist", float(c.get("extra_distance", 1.6)) * _crowd,
			-deg_to_rad(float(c.get("extra_pitch_deg", 10.0))) * _crowd)
	# Vue à l'épaule : le héros revient vers le centre de l'écran quand il est encerclé
	if _hero.get("camera_shoulder_scale") != null:
		_hero.set("camera_shoulder_scale", 1.0 - clampf(float(c.get("shoulder_center", 0.0)), 0.0, 1.0) * _crowd)


## Contour (et silhouette) du héros local, à la couleur de son emplacement (J1 en solo). Les alliés sont cernés par le
## HUD des alliés ; la silhouette suit `set_player_outline`, donc ils l'ont aussi en coop.
func _outline_hero() -> void:
	if not _hero.has_method("set_player_outline") or (_hero.get("_model_mats") as Array).is_empty():
		return
	var slot := maxi(int(_hero.get("slot")) if _hero.get("slot") != null else 1, 1)
	if _hero.has_meta(OUTLINE_META) and int(_hero.get_meta(OUTLINE_META)) == slot and _hero.has_meta(OWN_OUTLINE_META):
		return
	if _hero.has_meta(OUTLINE_META) and int(_hero.get_meta(OUTLINE_META)) == slot:
		# Déjà cerné par le HUD des alliés : on repose le même contour pour y ajouter la silhouette
		_hero.set_meta(OWN_OUTLINE_META, false)
	else:
		_hero.set_meta(OUTLINE_META, slot)
		_hero.set_meta(OWN_OUTLINE_META, true)
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var oc: Dictionary = waves.get("player_outline", {}) if waves.get("player_outline") is Dictionary else {}
	_hero.call("set_player_outline", PlayerColors.of(slot, waves), float(oc.get("thickness", 0.0)))


## Ennemis autour du héros (pression de la foule) et barres de vie posées sur lui, 10 fois par seconde.
func _scan(cam: Camera3D) -> void:
	_positions.clear()
	for b in _bars:
		if is_instance_valid(b):
			b.call("set_occluding", false)
	_bars.clear()
	var bc: Dictionary = _cfg.get("bars", {})
	var hc: Dictionary = _cfg.get("hero", {})
	var hero_r := hero_screen_rect(cam, _hero, float(hc.get("height_m", 1.9)), float(hc.get("width_m", 0.9))) \
		.grow(float(bc.get("hero_margin_px", 10.0)))
	var faded := float(bc.get("faded_alpha", 0.2))
	var speed := float(bc.get("fade_per_s", 8.0))
	for e in get_tree().get_nodes_in_group(&"enemy"):
		var en := e as Node3D
		if en == null or en.get("is_dead") == true:
			continue
		_positions.append(en.global_position)
		if not hero_r.has_area():
			continue
		var bar := en.get_node_or_null(^"HealthBar3D") as Node3D
		if bar == null or not bar.visible or not bar.has_method("set_occluding") or cam.is_position_behind(bar.global_position):
			continue
		if not bar.has_method("screen_size"):
			continue
		var c := cam.unproject_position(bar.global_position)
		var size: Vector2 = bar.call("screen_size", cam, pixels_per_meter(cam, bar.global_position))
		if Rect2(c - size * 0.5, size).intersects(hero_r):
			bar.call("set_occluding", true, faded, speed)
			_bars.append(bar)
	var oc := occlusion_config(_cfg)
	if bool(oc.get("enabled", false)):
		occlusion.scan(cam, _hero, hero_screen_rect(cam, _hero, float(hc.get("height_m", 1.9)),
			float(hc.get("width_m", 0.9))), get_tree().get_nodes_in_group(&"enemy"), oc)
	var cc: Dictionary = _cfg.get("camera_crowd", {})
	_crowd_target = crowd_weight(_hero.global_position, _positions, float(cc.get("radius", 4.5)),
		float(cc.get("start", 1.5)), float(cc.get("full", 4.5)))


## Réglages de l'occlusion (`hero_readability.occlusion`), vides si absents.
static func occlusion_config(cfg: Dictionary) -> Dictionary:
	var o: Variant = cfg.get("occlusion", {})
	return o if o is Dictionary else {}


## Chaque image : rectangle du héros à l'écran, puis fondu des ennemis et trou du décor. Seule la caméra qui dessine
## la fenêtre principale pose le trou (en écran partagé, chaque vue garderait sinon le trou d'un autre héros).
func _tick_occlusion(cam: Camera3D, delta: float) -> void:
	var oc := occlusion_config(_cfg)
	if not bool(oc.get("enabled", false)) or cam.get_viewport() != get_tree().root:
		occlusion.release()
		return
	var hc: Dictionary = _cfg.get("hero", {})
	_hero_rect = hero_screen_rect(cam, _hero, float(hc.get("height_m", 1.9)), float(hc.get("width_m", 0.9)))
	occlusion.tick(cam, _hero, _hero_rect, delta)


## Barres rendues opaques et caméra rendue au joueur (caméra d'un autre point de vue, aides coupées).
func _release_view() -> void:
	occlusion.release()
	for b in _bars:
		if is_instance_valid(b):
			b.call("set_occluding", false)
	_bars.clear()
	_crowd = 0.0
	_crowd_target = 0.0
	_crowd_below_s = 0.0
	if _hero != null and _hero.has_method("set_camera_assist") and \
			(float(_hero.get("camera_extra_distance")) != 0.0 or float(_hero.get("camera_pitch_offset")) != 0.0):
		_hero.call("set_camera_assist", 0.0, 0.0)
	if _hero != null and _hero.get("camera_shoulder_scale") != null:
		_hero.set("camera_shoulder_scale", 1.0)


## Aides coupées en cours de partie : ancien comportement (caméra, barres, et contour retiré s'il venait d'ici ; un
## contour du HUD des alliés est reposé sans silhouette).
func _release() -> void:
	_release_view()
	if _hero == null or not _hero.has_meta(OWN_OUTLINE_META):
		return
	var waves: Dictionary = GameData.get_domain("arena_waves")
	var slot := int(_hero.get_meta(OUTLINE_META, 1))
	if bool(_hero.get_meta(OWN_OUTLINE_META)):
		_hero.call("set_player_outline", PlayerColors.of(slot, waves), 0.0)
		_hero.remove_meta(OUTLINE_META)
	else:
		var oc: Dictionary = waves.get("player_outline", {}) if waves.get("player_outline") is Dictionary else {}
		_hero.call("set_player_outline", PlayerColors.of(slot, waves), float(oc.get("thickness", 0.0)))
	_hero.remove_meta(OWN_OUTLINE_META)
