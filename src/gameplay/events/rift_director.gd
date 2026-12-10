extends Node
## La Faille (GDD Événements aléatoires, section « La Faille ») — côté serveur, piloté par le directeur de vagues.
## Au début d'une pause, une Faille peut s'ouvrir (règles pures `rift_rules.gd`, flux `rift`) : un portail violet
## apparaît dans l'arène. [Interagir] au contact l'ouvre pour toute l'équipe : la vague suivante est renforcée,
## puis chaque héros vivant reçoit or + poussière de Faille et une offre au moins de rareté `reward_min_rarity` (rare depuis le 2026-11-22). L'ignorer ne coûte rien.
## Aucune référence à l'interface : signaux seulement.
##
##   rift.setup(server, mode, is_free)
##   rift.on_break_started(wave, boss_next, busy) → true si un portail s'ouvre
##   rift.on_wave_starting() → true si la vague qui commence est une vague de Faille
##   rift.on_wave_cleared() → récompense si la vague était une vague de Faille

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const RiftRules := preload("res://src/gameplay/events/rift_rules.gd")
const EventPoi := preload("res://src/gameplay/events/event_poi.gd")
const PORTAL_SHADER := preload("res://assets/shaders/hub_portal.gdshader")
const FxFlipbooks := preload("res://src/vfx/aaa/fx_flipbooks.gd")

## Un portail s'ouvre (bannière du HUD).
signal rift_announced(label: String, sub: String)
## Un joueur a ouvert la Faille : la prochaine vague est une vague de Faille.
signal rift_accepted(slot: int)
## La vague de Faille commence (bannière, repères violets).
signal rift_wave_started(label: String, sub: String)
## Récompense versée au joueur `slot` : l'interface ouvre son offre (au moins `min_rarity`).
signal rift_rewarded(slot: int, gains: Dictionary, min_rarity: String)

## Réglages `arena_waves.json` > `rift`.
var cfg := {}
var mode := "complete"
var server: Node
var state := RiftRules.new_state()
## Vrai entre l'ouverture par un joueur et le début de la vague suivante.
var accepted := false
## Vrai pendant une vague de Faille (renforts à l'apparition des ennemis, récompense à la fin).
var wave_active := false

var _portal: Area3D
var _is_free: Callable


func setup(match_server: Node, match_mode: String, is_free: Callable = Callable()) -> void:
	server = match_server
	mode = match_mode
	cfg = (GameData.get_domain("arena_waves").get("rift", {}) as Dictionary)
	_is_free = is_free


## Couleur de la Faille (violet de l'art bible).
func color() -> Color:
	return Color(str(cfg.get("color", "#a45cff")))


## Portail posé et pas encore ouvert.
func portal_open() -> bool:
	return is_instance_valid(_portal) and not accepted


func portal() -> Area3D:
	return _portal if is_instance_valid(_portal) else null


## R-F1 : début de pause. Tire la Faille (serveur seul) et pose le portail. `busy` : autre point d'intérêt présent.
func on_break_started(wave: int, boss_next: bool, busy: bool) -> bool:
	if server == null or not Rng.is_authority() or bool(server.call("is_over")):
		return false
	_remove_portal()
	accepted = false
	if not RiftRules.should_open(cfg, mode, wave, boss_next, busy, state, Rng.stream("rift")):
		return false
	_spawn_portal()
	Audio.play("rift_open", _portal.global_position if is_instance_valid(_portal) else Vector3.ZERO)
	rift_announced.emit(tr(str(cfg.get("label", "LA FAILLE S'OUVRE"))), tr(str(cfg.get("sub", ""))))
	return true


## Durée de pause à utiliser (R-F2) : au moins `decision_time` tant que le portail attend.
func break_time(base: float) -> float:
	return RiftRules.break_time(base, cfg, portal_open())


## Invite du portail pour le héros présent.
func rift_prompt(_hero: Node3D) -> String:
	if accepted:
		return tr("La Faille est ouverte")
	var gains: Dictionary = cfg.get("reward", {})
	var rarity := str((GameData.get_domain("loot_items").get("rarities", {}).get(
		str(cfg.get("reward_min_rarity", "rare")), {}) as Dictionary).get("label", "Rare"))
	return tr("[%s] Entrer : vague plus dure\n+%d or, %d poussière et choix %s ou mieux") % [
		Settings.binding_label("interact", "kb"), int(gains.get("gold", 0)), int(gains.get("rift_dust", 0)), rarity]


## R-F2, R-F5 : un joueur ouvre la Faille pour toute l'équipe (serveur seul). Renvoie {ok, reason}.
func request_open(hero: Node3D) -> Dictionary:
	if not Rng.is_authority():
		return {"ok": false, "reason": "not_authority"}
	if not portal_open():
		return {"ok": false, "reason": "no_portal"}
	if server == null or bool(server.call("is_over")):
		return {"ok": false, "reason": "match_over"}
	if not is_instance_valid(hero) or bool(hero.get("_dead")):
		return {"ok": false, "reason": "dead"}
	accepted = true
	var slot := _slot_of(hero)
	Audio.play("rift_enter", hero.global_position)
	if is_instance_valid(_portal):
		var tween := _portal.create_tween()
		tween.tween_property(_portal, "scale", Vector3(1.6, 1.6, 1.6), 0.35).set_ease(Tween.EASE_OUT)
		tween.tween_property(_portal, "scale", Vector3(0.05, 0.05, 0.05), 0.25).set_ease(Tween.EASE_IN)
		tween.tween_callback(_remove_portal)
	rift_accepted.emit(slot)
	return {"ok": true, "reason": ""}


## Début de vague : le portail se referme ; renvoie vrai si cette vague est une vague de Faille.
func on_wave_starting() -> bool:
	wave_active = accepted
	accepted = false
	_remove_portal()
	if wave_active:
		rift_wave_started.emit(tr(str(cfg.get("wave_label", "VAGUE DE FAILLE"))), tr(str(cfg.get("wave_sub", ""))))
	return wave_active


## Multiplicateurs d'apparition d'un ennemi de la vague en cours ({health, damage} = 1 hors vague de Faille).
func spawn_mults() -> Dictionary:
	if not wave_active:
		return {"health": 1.0, "damage": 1.0}
	return {"health": float(cfg.get("health_mult", 1.0)), "damage": float(cfg.get("damage_mult", 1.0))}


## R-F4 : fin de la vague de Faille → chaque héros vivant reçoit `reward` et une offre. Renvoie le nombre de héros payés.
func on_wave_cleared() -> int:
	if not wave_active:
		return 0
	wave_active = false
	if server == null or not Rng.is_authority() or bool(server.call("is_over")):
		return 0
	var gains: Dictionary = (cfg.get("reward", {}) as Dictionary).duplicate()
	var min_rarity := str(cfg.get("reward_min_rarity", "epique"))
	var paid := 0
	var heroes: Array = server.call("heroes")
	for i in heroes.size():
		var hero: Variant = heroes[i]
		if not is_instance_valid(hero) or bool((hero as Node).get("_dead")):
			continue
		# Emplacement stable du héros (plan multijoueur E05a ; avant : son rang d'inscription, faux quand le héros
		# local occupe l'emplacement 2). Solo : 1, inchangé.
		var slot := _slot_of(hero as Node3D)
		if not gains.is_empty():
			server.call("grant", slot, gains)
		rift_rewarded.emit(slot, gains, min_rarity)
		paid += 1
	return paid


## Retire tout (boss, fin de partie).
func clear() -> void:
	accepted = false
	wave_active = false
	_remove_portal()


func snapshot() -> Dictionary:
	return state.duplicate()


## Reprise (toujours sur une pause) : compteurs seulement ; une Faille non ouverte est perdue.
func restore(data: Dictionary) -> void:
	state = RiftRules.new_state()
	for key: String in state:
		if data.has(key):
			state[key] = int(data[key])


func _slot_of(hero: Node3D) -> int:
	var own: Variant = hero.get("slot") if is_instance_valid(hero) else null
	if own != null and int(own) >= 1:
		return int(own)
	var heroes: Array = server.call("heroes") if server != null else []
	return maxi(heroes.find(hero), 0) + 1


func _remove_portal() -> void:
	if is_instance_valid(_portal):
		Audio.play("rift_close", _portal.global_position)
		_portal.queue_free()
	_portal = null


func _spawn_portal() -> void:
	var parent := get_parent()
	if parent == null:
		return
	_portal = EventPoi.new()
	_portal.name = "RiftPortal"
	_portal.set("director", self)
	_portal.set("title", tr("La Faille"))
	_portal.set("prompt_method", "rift_prompt")
	_portal.set("interact_method", "request_open")
	_portal.set("accent", color())
	_portal.set("pedestal", false)
	_portal.position = _portal_position()
	parent.add_child(_portal)
	_portal.add_child(_portal_visual())
	play_portal_hum(_portal)


static func play_portal_hum(portal_node: Node3D) -> void:
	if DisplayServer.get_name() == "headless":
		return
	var hum := preload("res://assets/audio/sfx/qvantor_portal_hum.wav").duplicate() as AudioStreamWAV
	hum.loop_mode = AudioStreamWAV.LOOP_FORWARD
	hum.loop_end = roundi(hum.get_length() * hum.mix_rate)
	var ambience := AudioStreamPlayer3D.new()
	ambience.stream = hum
	ambience.bus = &"Effets"
	ambience.volume_db = float(GameData.get_domain("audio").get("portal_hum_db", -16.0))
	portal_node.add_child(ambience)
	ambience.play()


## Voile vertical qui tourne (shader du portail du hub, teinté violet), face à la caméra la plupart du temps.
func _portal_visual() -> Node3D:
	return portal_visual(color())


## Voile de la Faille à la couleur `c`, sans logique de partie (aussi posé par le tutoriel, 2026-12-02), avec son
## vortex animé en boucle (planche `rift_swirl`).
static func portal_visual(c: Color) -> Node3D:
	var root := Node3D.new()
	root.name = "Voile"
	var veil := MeshInstance3D.new()
	var quad := QuadMesh.new()
	quad.size = Vector2(3.4, 4.2)
	veil.mesh = quad
	veil.position.y = 2.2
	var mat := ShaderMaterial.new()
	mat.shader = PORTAL_SHADER
	mat.set_shader_parameter("core", Vector3(c.r * 1.2, c.g * 0.9, c.b))
	mat.set_shader_parameter("rim", Vector3(c.r * 0.6, c.g * 0.3, c.b * 0.9))
	mat.set_shader_parameter("strength", 1.6)
	mat.set_shader_parameter("speed", 0.35)
	veil.material_override = mat
	veil.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	root.add_child(veil)
	var cross := veil.duplicate() as MeshInstance3D
	cross.rotation.y = PI * 0.5
	root.add_child(cross)
	var light := OmniLight3D.new()
	light.light_color = c
	light.light_energy = 2.2
	light.omni_range = 6.0
	light.position.y = 1.6
	light.shadow_enabled = false
	root.add_child(light)
	# Vortex en planche animée au cœur du voile (audit AAA 2026-12-09, constat 16 ; `flipbooks > loops > rift_portal`)
	FxFlipbooks.attach_loop(root, "rift_portal", c)
	var tween := root.create_tween().set_loops()
	tween.tween_property(root, "rotation:y", TAU, 6.0).from(0.0)
	return root


## Position : anneau autour du centre de l'arène, sol libre, loin des héros (flux `rift`).
func _portal_position() -> Vector3:
	var events_cfg := GameData.get_domain("events")
	var rng: RefCounted = Rng.stream("rift")
	var rmin := float(events_cfg.get("poi_ring_min", 5.0))
	var rmax := float(events_cfg.get("poi_ring_max", 12.0))
	var min_hero := float(events_cfg.get("poi_hero_distance", 3.5))
	var heroes: Array = server.call("heroes") if server != null else []
	var fallback := Vector3.ZERO
	for attempt in int(events_cfg.get("poi_attempts", 20)):
		var angle: float = rng.call("range_f", 0.0, TAU)
		var radius: float = rng.call("range_f", rmin, rmax)
		var pos := Vector3(cos(angle) * radius, 0.0, sin(angle) * radius)
		if attempt == 0:
			fallback = pos
		var near := false
		for h: Variant in heroes:
			if is_instance_valid(h) and Vector2(pos.x - (h as Node3D).global_position.x,
					pos.z - (h as Node3D).global_position.z).length() < min_hero:
				near = true
		if near or (_is_free.is_valid() and not bool(_is_free.call(pos))):
			continue
		return pos
	return fallback
