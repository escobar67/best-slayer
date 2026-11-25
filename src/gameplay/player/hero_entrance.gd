extends Node
## Arrivée, mort, réapparition et relève d'un héros (présentation locale, ADR-0005 ; cadrage 2026-11-25).
## Lit `hero.hero["entrance"]` (assets/data/heroes/<id>.json) et anime le corps visuel (`Body`) avec les courbes pures de
## `entrance_rules.gd`. Ne modifie jamais la simulation : position, PV, collisions et invulnérabilité restent ceux du
## héros ; le verrou des commandes pendant l'arrivée est posé par `Player.begin_entrance`.
##
## Coop : seul le héros local reçoit les effets complets ; ceux des alliés sont allégés (Feedback R9), sans pilier
## ni éclair. Aucun ralenti (ADR-0005 : pas d'Engine.time_scale en réseau).
##
## Exemple (Player._ready) :
##   var e := HeroEntrance.new(); add_child(e); e.setup(self, body)

const Rules := preload("res://src/gameplay/player/entrance_rules.gd")
const Fx := preload("res://src/core/fx.gd")

var hero: CharacterBody3D
var body: Node3D

var _cfg: Dictionary = {}
var _phase := ""
var _style := ""
var _time := 0.0
var _length := 0.0
var _base_position := Vector3.ZERO
var _base_yaw := 0.0
var _fired := {}


## Branche le nœud sur le héros et son corps visuel. Sans bloc `entrance` dans les données, il reste inactif.
func setup(p_hero: CharacterBody3D, p_body: Node3D) -> void:
	hero = p_hero
	body = p_body
	var data: Variant = hero.get("hero")
	_cfg = (data as Dictionary).get("entrance", {}) if data is Dictionary else {}
	set_process(false)
	if _cfg.is_empty():
		return
	hero.connect("respawned", _on_respawned)


## Vrai si le héros a des données d'entrée.
func is_active() -> bool:
	return not _cfg.is_empty()


## Vrai pendant qu'une séquence tourne.
func is_playing() -> bool:
	return _phase != ""


## Durée (s) de la phase `phase`, 0 si elle n'existe pas.
func length_of(phase: String) -> float:
	var block: Variant = _cfg.get(phase, {})
	return Rules.duration(block as Dictionary, 1.0) if block is Dictionary else 0.0


## Lance `phase` ("arrival", "death", "respawn", "revive"). Renvoie faux si le héros n'a pas de données pour elle.
func play(phase: String) -> bool:
	if _cfg.is_empty() or body == null:
		return false
	var block: Variant = _cfg.get(phase, {})
	if not (block is Dictionary) or (block as Dictionary).is_empty():
		return false
	_phase = phase
	_style = str(_cfg.get("style", "plant"))
	_length = Rules.duration(block as Dictionary, 1.0)
	_time = 0.0
	_fired.clear()
	if phase != "death":
		_base_position = Vector3.ZERO
	else:
		_base_position = body.position
	_base_yaw = body.rotation.y
	set_process(true)
	_apply(0.0)
	return true


func _process(delta: float) -> void:
	if _phase == "":
		set_process(false)
		return
	_time += delta
	var u := clampf(_time / _length, 0.0, 1.0)
	_apply(u)
	_fire_events(u)
	if u >= 1.0:
		_finish()


func _apply(u: float) -> void:
	var s := Rules.sample(_phase_curve(), _style, u, _cfg.get(_phase, {}) as Dictionary)
	body.position = _base_position + Vector3(0.0, float(s["up"]), 0.0) - _forward() * float(s["back"])
	body.scale = s["scale"]
	body.rotation.y = _base_yaw + float(s["yaw"])
	body.visible = bool(s["visible"])


func _phase_curve() -> String:
	return _phase


## Effets aux instants `fx` de la phase (`[{"at": 0.45, "kind": "slam"}, ...]`), une seule fois chacun.
func _fire_events(u: float) -> void:
	var block: Dictionary = _cfg.get(_phase, {})
	var events: Variant = block.get("fx", [])
	if not (events is Array):
		return
	for i in (events as Array).size():
		var ev: Dictionary = events[i]
		if _fired.has(i) or u < float(ev.get("at", 0.0)):
			continue
		_fired[i] = true
		_effect(str(ev.get("kind", "")))


## Effets des temps forts (2026-11-25 : impacts au sol sans anneau ni fissures, Fx.ground_hit, GDD feedback-et-juice R-F6).
func _effect(kind: String) -> void:
	var parent := hero.get_parent()
	if parent == null:
		return
	var color := Color(str(_cfg.get("color", "#40f2d9")))
	var pos := hero.global_position
	var full: bool = bool(hero.get("is_local")) or not _cfg.get("lighten_allies", true)
	match kind:
		"slam":
			Fx.ground_hit(parent, pos, 3.2, Color(color, 0.9), 0.35)
			if full:
				Fx.nova(parent, pos + Vector3.UP * 0.2, 2.6, color, 8)
		"embers":
			Fx.flame(parent, pos + Vector3.UP * 0.9, color, 0.5, 0.5)
		"rift":
			Fx.ground_hit(parent, pos, 2.4, Color(color, 0.9), 0.5)
			if full:
				Fx.pillar(parent, pos, color, 1.0, 5.0, 0.5)
		"echo":
			Fx.streak(parent, pos + Vector3.UP * 1.0, pos + Vector3.UP * 1.0 - _forward() * 5.0, color, 0.05, 0.25)
		"rise":
			Fx.ground_hit(parent, pos, 3.0, Color(color, 0.9), 0.5)
			if full:
				Fx.pillar(parent, pos, color, 1.2, 8.0, 0.6)
		"fall":
			Fx.ground_hit(parent, pos, 1.8, Color(color, 0.6), 0.4)


func _forward() -> Vector3:
	return Vector3(-sin(_base_yaw), 0.0, -cos(_base_yaw))


func _finish() -> void:
	var was := _phase
	_phase = ""
	set_process(false)
	if was == "death":
		# Corps à terre : on garde l'état final, la réapparition le remet debout
		body.position = _base_position
		body.scale = Rules.LYING_SCALE
		body.rotation.y = _base_yaw
		body.visible = true
		return
	body.position = Vector3.ZERO
	body.scale = Vector3.ONE
	body.rotation.y = _base_yaw
	body.visible = true


## Réapparition : « revive » si le héros a été relevé par un allié, sinon « respawn » (solo ou délai en coop).
func _on_respawned() -> void:
	var revived := bool(hero.get("last_respawn_revived"))
	if not play("revive" if revived else "respawn"):
		_phase = ""
		set_process(false)
