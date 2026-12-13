extends RefCounted
## Caméra verrouillée sur un boss pendant son apparition (2026-12-10, demande de Juan David : « quand les boss
## apparaissent, tous les boss, que ce soit en jeu, en tutoriel ou en practice tool, il faut que la caméra se lock sur
## eux le temps de leur apparition, et dès qu'ils sont apparus, on a de nouveau le contrôle de la caméra »).
##
## Une seule règle pour tous les boss et tous les modes : elle ne lit que le groupe « boss », jamais qui l'a fait
## apparaître (vague, Entraînement, Double Boss, réplique réseau). Un boss est suivi dès qu'il est vu dans son état
## d'entrée (`BossBase.State.INTRO`). Le verrou tombe quand il en sort, meurt ou est retiré, et au plus tard après son
## `intro_time` + `max_extra_s` (garde-fou : une réplique réseau dont l'état ne bouge pas ne garde jamais la caméra).
## Un boss déjà vu ne reverrouille jamais la caméra.
## Pendant le verrou, `HeroCamera.turn` ignore les gestes du joueur et la caméra tourne en douceur vers le boss ; à la
## fin, le joueur reprend la main là où est la caméra, sans saut. Présentation locale seulement (ADR-0005).
## Réglages : `feedback.json > boss_focus`.
##
## Exemple (fait par `HeroCamera.update`) :
##   var target := focus.tick(get_tree().get_nodes_in_group("boss"), delta)
##   if target != null: ...tourner la caméra vers BossFocus.aim_point(target, focus.cfg)

## Valeur de `BossBase.State.INTRO`.
const INTRO_STATE := 0

var cfg := {}
## Boss suivis : id d'instance → secondes restantes avant la fin forcée du verrou.
var _left := {}
## Boss déjà vus (en entrée ou non) : chacun ne verrouille qu'une fois.
var _seen := {}


func _init(c: Dictionary = {}) -> void:
	cfg = c


func enabled() -> bool:
	return bool(cfg.get("enabled", true))


## Vrai tant qu'un boss suivi est encore dans son entrée.
func locked() -> bool:
	return not _left.is_empty()


## Vrai si `boss` joue son entrée : vivant, et dans l'état INTRO (un nœud sans état, comme une réplique, compte comme
## entrant ; c'est alors `intro_time` qui borne le verrou).
static func entering(boss: Object) -> bool:
	if not is_instance_valid(boss) or bool(boss.get("is_dead")):
		return false
	var s: Variant = boss.get("state")
	return s == null or int(s) == INTRO_STATE


## Durée maximale du verrou pour `boss` : `boss.intro_time` (bosses.json) + `max_extra_s`.
func max_lock_s(boss: Object) -> float:
	var data: Variant = boss.get("boss")
	var intro := float((data as Dictionary).get("intro_time", 2.0)) if data is Dictionary else 2.0
	return intro + float(cfg.get("max_extra_s", 0.5))


## Un pas : suit les boss qui viennent d'apparaître, lâche ceux dont l'entrée est finie (`dt` s écoulées). Renvoie le
## boss à regarder (le premier de `bosses` encore suivi), ou null quand la caméra est libre.
func tick(bosses: Array, dt: float) -> Node3D:
	if not enabled():
		_left.clear()
		return null
	for b: Variant in bosses:
		var n := b as Node3D
		if n == null or not is_instance_valid(n):
			continue
		var id := n.get_instance_id()
		if _seen.has(id):
			continue
		_seen[id] = true
		if entering(n):
			_left[id] = max_lock_s(n)
	var target: Node3D = null
	for id: int in _left.keys():
		var n := instance_from_id(id) as Node3D
		_left[id] = float(_left[id]) - dt
		if n == null or not entering(n) or float(_left[id]) <= 0.0:
			_left.erase(id)
	for b: Variant in bosses:
		var n := b as Node3D
		if n != null and is_instance_valid(n) and _left.has(n.get_instance_id()):
			target = n
			break
	if target == null:
		_left.clear()   # un boss suivi sorti du groupe (retiré) ne garde pas la caméra
	return target


## Point visé sur le boss : sa position plus `aim_up_m` × l'échelle de son modèle (`bosses.json > model > scale`).
static func aim_point(boss: Node3D, c: Dictionary) -> Vector3:
	# Entrée mise en scène (porte de forge, boss_door_arrival.gd) : elle peut viser ailleurs que le boss un moment
	if boss.has_meta(&"intro_focus"):
		var stage: Variant = boss.get_meta(&"intro_focus")
		if is_instance_valid(stage) and (stage as Object).has_method("focus_point"):
			var p: Variant = (stage as Object).call("focus_point")
			if p is Vector3:
				return p
	var data: Variant = boss.get("boss")
	var scale := 1.0
	if data is Dictionary and (data as Dictionary).get("model") is Dictionary:
		scale = float(((data as Dictionary)["model"] as Dictionary).get("scale", 1.0))
	return boss.global_position + Vector3.UP * float(c.get("aim_up_m", 1.6)) * clampf(scale, 0.5, 4.0)


## Hauteur (m) du sujet d'une entrée mise en scène à cadrer en gros plan (la porte de forge pendant les coups) ; -1
## sans mise en scène : pas de zoom.
static func staged_size(boss: Node3D) -> float:
	if not boss.has_meta(&"intro_focus"):
		return -1.0
	var stage: Variant = boss.get_meta(&"intro_focus")
	if not is_instance_valid(stage) or not (stage as Object).has_method("focus_size_m"):
		return -1.0
	return float((stage as Object).call("focus_size_m"))


## Champ de vision vertical (°) qui fait occuper `share` de la hauteur d'écran à un sujet de `size_m` m vu à `dist_m` m,
## borné entre `min_deg` et `max_deg`. Pur.
##   zoom_fov(11.0, 40.0, 0.42, 34.0, 75.0) → ≈ 37°
static func zoom_fov(size_m: float, dist_m: float, share: float, min_deg: float, max_deg: float) -> float:
	if size_m <= 0.0 or dist_m <= 0.01 or share <= 0.0:
		return max_deg
	var view_h := size_m / share
	return clampf(rad_to_deg(2.0 * atan(view_h * 0.5 / dist_m)), min_deg, max_deg)


## Lacet et tangage (radians, x = lacet, y = tangage) qui font regarder de `from` vers `to`. Lacet 0 = vers −Z (la
## caméra de jeu, `Vector3.FORWARD.rotated(UP, lacet)`) ; tangage négatif = regard plongeant. Pure.
## Exemple : `look_angles(Vector3.ZERO, Vector3(0, 0, -10))` → (0, 0).
static func look_angles(from: Vector3, to: Vector3) -> Vector2:
	var d := to - from
	var flat := Vector2(d.x, d.z).length()
	if flat < 0.001:
		return Vector2(NAN, NAN)   # boss sous la caméra : pas de direction définie
	return Vector2(atan2(-d.x, -d.z), atan2(d.y, flat))


## Avance l'angle `current` vers `target` (radians) avec un amorti exponentiel de vitesse `k` (/s), par le plus court
## chemin. Pure. Exemple : `approach(0.0, PI / 2, 8.0, 1.0)` ≈ PI / 2.
static func approach(current: float, target: float, k: float, dt: float) -> float:
	return lerp_angle(current, target, 1.0 - exp(-maxf(k, 0.0) * maxf(dt, 0.0)))


## Vrai si `boss` se bat (vivant, entrée finie) à moins de `range_m` m de `from` : la caméra du combat de boss recule
## (`feedback.json > boss_fight_camera`, audit AAA point 14). Pur sur l'objet lu.
static func fighting(boss: Object, from: Vector3, range_m: float) -> bool:
	if not is_instance_valid(boss) or bool(boss.get("is_dead")) or entering(boss) or not boss is Node3D:
		return false
	return (boss as Node3D).global_position.distance_to(from) <= range_m


## Part (0 à 1) du recul de combat qui avance vers `target` en `dt` s à la vitesse `k` (/s). Pure.
static func ease_share(share: float, target: float, k: float, dt: float) -> float:
	return lerpf(share, target, 1.0 - exp(-k * dt))
