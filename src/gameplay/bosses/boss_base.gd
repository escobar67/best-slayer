extends "res://src/gameplay/enemies/enemy_base.gd"
## Base commune des boss (GDD Boss scriptés).
## Entrée en scène (invulnérable), choix d'attaque pondéré au hasard à graine (flux « boss », jamais 3 fois
## la même), préparation télégraphiée (≥ 0,5 s), phase active, récupération ; phase 2 à un seuil de PV
## (sans saut de phase) ; jamais interrompu : jauge de DÉSÉQUILIBRE → étourdi 3 s, dégâts subis ×1,25.
## Chaque boss remplit les crochets _on_windup_start, _windup_visual, _on_release, _active_tick, _boss_tick.
##
## Machine à états (durées en ticks, ADR-0006 ; valeurs dans assets/data/bosses.json) :
## | État        | Entrée                         | Sortie                                              |
## |-------------|--------------------------------|-----------------------------------------------------|
## | INTRO       | apparition                     | intro_time écoulé (héros vivant présent) → CHOOSE   |
## | CHOOSE      | fin de récupération            | attaque tirée → WINDUP ; rien de prêt → REPOSITION  |
## | REPOSITION  | aucune attaque prête (F3)      | reposition_time → CHOOSE                            |
## | WINDUP      | attaque tirée                  | télégraphe (≥ 30 ticks) → ACTIVE ou RECOVER         |
## | ACTIVE      | attaque à phase active         | finish_active() → RECOVER (ou attaque enchaînée)    |
## | RECOVER     | fin d'attaque                  | recover × phase_recover_mult^(phase−1) → CHOOSE     |
## | TRANSITION  | seuil de PV franchi            | phase_transition → CHOOSE (nouvelle liste)          |
## | STUNNED     | déséquilibre plein             | stun_time → CHOOSE (ou TRANSITION si seuil atteint) |

signal boss_health_changed(current: float, maximum: float)
signal stagger_changed(value: float, maximum: float)
signal phase_changed(phase: int)
## Jauge de déséquilibre pleine : début de l'Étourdi (3 s, dégâts reçus ×1,25)
signal staggered

enum State { INTRO, CHOOSE, WINDUP, ACTIVE, RECOVER, TRANSITION, STUNNED, REPOSITION }

const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const BossAttackSelector := preload("res://src/gameplay/bosses/boss_attack_selector.gd")
const BossPhases := preload("res://src/gameplay/bosses/boss_phases.gd")
const BossStagger := preload("res://src/gameplay/bosses/boss_stagger.gd")

## Clé dans assets/data/bosses.json
@export var boss_id := "contremaitre"
## `xp_scale` (hérité de enemy_base.gd) : 1 pour le 1er boss de mi-parcours (40 XP), 2 pour le 2e (80 XP)…

var boss := {}
var stagger_cfg := {}
var state := State.INTRO
## Phases par seuils de PV (R5) ; `phase` en est la lecture
var phases: RefCounted
var phase: int:
	get: return int(phases.get("phase")) if phases else 1
var phase_change_cfg := {}
## Jauge de déséquilibre (R6, F2) ; `stagger` en est la valeur
var stagger_gauge: RefCounted
var stagger: float:
	get: return float(stagger_gauge.get("value")) if stagger_gauge else 0.0
var coop_cfg := {}
var _last_stagger_sent := -1.0
## Ticks passés dans l'état courant
var _state_ticks := 0
## Même durée en secondes (pour les effets visuels des boss)
var _state_time: float:
	get: return float(_state_ticks) / float(BossRules.TICKS_PER_SECOND)
var _attack := ""
var _attack_cfg := {}
## Sélection pondérée des attaques (F3)
var selector: RefCounted
var selection_cfg := {}
## Préparation de l'attaque courante, en ticks et en secondes
var _windup_ticks := 30
var _windup := 0.5
var _recover_override_ticks := -1
## Multiplicateur de dégâts du créneau (boss de 20:00 : ×1,4)
var damage_scale := 1.0
var _waves: Array = []
## Ticks restants de l'onde de recul du changement de phase (sans dégâts)
var _push_ticks_left := 0


func _setup() -> void:
	var all := GameData.get_domain("bosses")
	boss = all.get(boss_id, {})
	stagger_cfg = all.get("stagger", {})
	selection_cfg = all.get("selection", {})
	selector = BossAttackSelector.new(boss.get("attacks", {}), selection_cfg)
	phase_change_cfg = all.get("phase_change", {})
	coop_cfg = all.get("coop", {})
	phases = BossPhases.new(phase_thresholds())
	stagger_gauge = BossStagger.new(stagger_cfg, hero_count(), float(coop_cfg.get("stagger_per_extra_hero", 0.5)))
	# F1 (créneau, via health_multiplier) × F4 (coop : +75 % par héros en plus)
	max_health = float(boss.get("health", 4000.0)) * health_multiplier \
			* BossRules.coop_health_mult(hero_count(), float(coop_cfg.get("health_per_extra_hero", 0.75)))
	health = max_health
	move_speed = float(boss.get("speed", 3.0))
	xp_value = roundi(float(boss.get("xp", 40)) * xp_scale)
	stat_block.add_modifier(&"knockback_resist", "flat", 1.0, "boss")
	health_bar.visible = false
	health_bar.set_process(false)
	add_to_group("boss")
	_boss_setup()


func _ready() -> void:
	super._ready()
	health_bar.visible = false
	boss_health_changed.emit(health, max_health)


# --- Crochets à remplir ---------------------------------------------------------------------------

func _boss_setup() -> void:
	pass


func _on_windup_start(_attack_id: String) -> void:
	pass


func _windup_visual(_t: float, _delta: float, _to_player: Vector3) -> void:
	pass


## Fin de la préparation. Renvoie true si l'attaque a une phase active (sinon → récupération).
func _on_release(_attack_id: String) -> bool:
	return false


## Phase active : renvoie la vitesse voulue ; appeler finish_active() pour terminer.
func _active_tick(_delta: float) -> Vector3:
	finish_active()
	return Vector3.ZERO


## Appelé à chaque image (projectiles, ondes…)
func _boss_tick(_delta: float) -> void:
	pass


## Déplacement quand aucune attaque n'est prête
func _idle_move(to_player: Vector3, dist: float) -> Vector3:
	return to_player / maxf(dist, 0.01) * move_speed


func _cleanup_effects() -> void:
	pass


func _on_phase_changed(_new_phase: int) -> void:
	pass


## Seuils de PV des phases (fractions décroissantes), ex. [0.5] ou [0.66, 0.33]
func phase_thresholds() -> Array:
	if boss.has("phases"):
		return boss["phases"]
	return [float(boss.get("phase2_at", 0.5))]


# --- Boucle ---------------------------------------------------------------------------------------

func _think(delta: float) -> Vector3:
	# Autorité serveur (ADR-0006) : un client ne décide rien et ne tire aucun hasard de boss
	if not Rng.is_authority():
		return Vector3.ZERO
	_state_ticks += 1
	selector.tick()
	var stun_over := bool(stagger_gauge.call("tick"))
	_emit_stagger()
	_boss_tick(delta)
	_update_shockwaves(delta)
	_update_phase_push(delta)
	var to_player := player_offset()
	var dist := to_player.length()
	match state:
		State.INTRO:
			# Cas limite : héros tous morts ou en réapparition → l'entrée attend le retour d'un héros
			if not has_target():
				_state_ticks = 0
			if _state_ticks >= BossRules.to_ticks(float(boss.get("intro_time", 2.0))):
				_enter(State.CHOOSE)
		State.TRANSITION:
			if _state_ticks >= BossRules.to_ticks(float(boss.get("phase_transition", 1.5))):
				_enter(State.CHOOSE)
		State.STUNNED:
			body.rotation.z = sin(_state_time * 12.0) * 0.08
			if stun_over or not bool(stagger_gauge.call("is_stunned")):
				body.rotation.z = 0.0
				# Seuil atteint pendant l'Étourdi : l'Étourdi se termine d'abord, puis la phase change
				if bool(phases.get("pending")):
					_start_phase_change()
				else:
					_enter(State.CHOOSE)
		State.CHOOSE:
			if not has_target():
				return Vector3.ZERO
			face(to_player, delta)
			var id := str(selector.call("choose", Rng.stream("boss"), phase, dist))
			if id == "":
				# F3 : rien de prêt → le boss se repositionne 0,5 s
				_attack = ""
				_enter(State.REPOSITION)
				return _idle_move(to_player, dist)
			_begin_attack(id)
		State.REPOSITION:
			if _state_ticks >= BossRules.to_ticks(float(selection_cfg.get("reposition_time", 0.5))):
				_enter(State.CHOOSE)
			if has_target():
				face(to_player, delta)
				return _idle_move(to_player, dist)
		State.WINDUP:
			var t := clampf(float(_state_ticks) / float(_windup_ticks), 0.0, 1.0)
			set_glow(t * 4.0)
			_windup_visual(t, delta, to_player)
			if _state_ticks >= _windup_ticks:
				set_glow(0.0)
				body.scale = Vector3.ONE
				_recover_override_ticks = -1
				if _on_release(_attack):
					_enter(State.ACTIVE)
				else:
					_end_attack()
		State.ACTIVE:
			return _active_tick(delta)
		State.RECOVER:
			var rec := _recover_override_ticks
			if rec < 0:
				rec = BossRules.recover_ticks(float(_attack_cfg.get("recover", 1.0)), phase,
						float(selection_cfg.get("phase_recover_mult", 0.8)))
			if _state_ticks >= rec:
				_enter(State.CHOOSE)
	return Vector3.ZERO


## Termine la phase active ; `recover_override` (s) remplace la récupération (ex. sonné contre un mur).
func finish_active(recover_override := -1.0) -> void:
	_recover_override_ticks = BossRules.to_ticks(recover_override) if recover_override >= 0.0 else -1
	_end_attack()


## Fin d'attaque : récupération, ou attaque enchaînée (données `chain` : {attack, min_phase}), elle aussi télégraphiée.
func _end_attack() -> void:
	var chain: Dictionary = _attack_cfg.get("chain", {})
	if not chain.is_empty() and phase >= int(chain.get("min_phase", 1)) and _recover_override_ticks < 0 \
			and (boss.get("attacks", {}) as Dictionary).has(str(chain.get("attack", ""))):
		var next_id := str(chain["attack"])
		selector.call("record", next_id)
		_begin_attack(next_id)
		return
	_enter(State.RECOVER)


## Lance la préparation (télégraphe ≥ min_telegraph, R3) de l'attaque `id`.
func _begin_attack(id: String) -> void:
	_attack = id
	_attack_cfg = (boss.get("attacks", {}) as Dictionary)[id]
	_windup_ticks = BossRules.telegraph_ticks(float(_attack_cfg.get("windup", 0.7)),
			float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
	_windup = float(_windup_ticks) / float(BossRules.TICKS_PER_SECOND)
	Audio.play("telegraph", global_position)
	_on_windup_start(_attack)
	_enter(State.WINDUP)


## Dégâts d'une attaque : multiplicateur du boss × créneau (F1) × rage après 30:00 (R8).
func boss_damage(base: float) -> float:
	var rage := float(get_parent().call("rage_mult")) if get_parent().has_method("rage_mult") else 1.0
	return BossRules.scaled_damage(base, float(boss.get("damage_mult", 1.0)), damage_scale, rage)


# --- Dégâts reçus, phases, déséquilibre ------------------------------------------------------------

func is_invulnerable_now() -> bool:
	return state == State.INTRO or state == State.TRANSITION


## Étourdi : dégâts subis ×1,25 (appliqué avant l'armure par Combat.apply).
func incoming_multiplier(_packet: RefCounted) -> float:
	return float(stagger_gauge.call("taken_mult"))


## Nombre de héros de la partie (coop R10), au moins 1.
func hero_count() -> int:
	return maxi(get_tree().get_nodes_in_group("player").size(), 1) if is_inside_tree() else 1


## Étiquette de déséquilibre d'un coup reçu (surchargée par la Mère-Crachat pour ses orbes géants).
func _stagger_tag(packet: RefCounted) -> String:
	return str(packet.tag)


func _take_damage(dmg: float, packet: RefCounted) -> void:
	if is_dead:
		return
	# Déséquilibre d'abord : un coup qui remplit la jauge ET atteint un seuil étourdit, puis la phase change après
	var back := BossStagger.is_back_hit(forward(), global_position, packet.origin, float(stagger_gauge.get("back_angle_deg")))
	if bool(stagger_gauge.call("add_hit", _stagger_tag(packet), back)):
		_cleanup_effects()
		_enter(State.STUNNED)
		Fx.ring(get_parent(), global_position, 3.0, Color(1.0, 0.85, 0.3, 0.9))
		staggered.emit()
	_emit_stagger()
	# Pas de saut de phase : les PV s'arrêtent au seuil, le reste est perdu
	var next_t: float = phases.call("next_threshold_hp", max_health)
	dmg = float(phases.call("clamp_damage", health, max_health, dmg))
	if dmg > 0.0:
		super._take_damage(dmg, packet)
		health_bar.visible = false  # la vie du boss est affichée en haut de l'écran (HUD), pas au-dessus de lui
	if not is_dead and bool(phases.call("reached", health, max_health)):
		health = next_t
		if state == State.STUNNED:
			phases.set("pending", true)
		elif state != State.TRANSITION:
			_start_phase_change()
	boss_health_changed.emit(maxf(health, 0.0), max_health)


## R5 : changement de phase — invulnérable `phase_transition` s, onde qui repousse les héros sans dégâts,
## nouvelle liste d'attaques (filtrée par phase dans BossAttackSelector).
func _start_phase_change() -> void:
	phases.call("advance")
	_cleanup_effects()
	_enter(State.TRANSITION)
	add_shake_to_heroes(0.8)
	_push_ticks_left = BossRules.to_ticks(float(phase_change_cfg.get("push_time", 0.3)))
	Fx.ring(get_parent(), global_position, float(phase_change_cfg.get("push_radius", 8.0)), Color(1.0, 0.85, 0.6, 0.8))
	_on_phase_changed(phase)
	phase_changed.emit(phase)


## Onde de recul du changement de phase : déplace les héros proches vers l'extérieur, sans paquet de dégâts.
func _update_phase_push(delta: float) -> void:
	if _push_ticks_left <= 0:
		return
	_push_ticks_left -= 1
	var radius := float(phase_change_cfg.get("push_radius", 8.0))
	var speed := float(phase_change_cfg.get("push_speed", 14.0))
	for hero_node in get_tree().get_nodes_in_group("player"):
		var hero := hero_node as Node3D
		var away := hero.global_position - global_position
		away.y = 0.0
		if away.length() <= radius and away.length() > 0.01:
			hero.global_position += away.normalized() * speed * delta


func _die(killed_by_hero := true) -> void:
	_cleanup_effects()
	for w: Dictionary in _waves:
		if is_instance_valid(w["node"]):
			(w["node"] as Node).queue_free()
	_waves.clear()
	super._die(killed_by_hero)


func _emit_stagger() -> void:
	var v := stagger
	if not is_equal_approx(v, _last_stagger_sent):
		_last_stagger_sent = v
		stagger_changed.emit(v, float(stagger_gauge.get("threshold")))


func _enter(s: State) -> void:
	state = s
	_state_ticks = 0
	if s != State.WINDUP:
		set_glow(0.0)


func add_shake_to_heroes(amount: float) -> void:
	for node in get_tree().get_nodes_in_group("player"):
		if node.has_method("add_shake"):
			node.call("add_shake", amount)


# --- Onde de choc en anneau (à sauter) ----------------------------------------------------------------

## Anneau qui s'étend de r0 à r1 en `dur` s ; touche une fois les héros AU SOL dans sa bande.
func spawn_shockwave(r0: float, r1: float, dur: float, width: float, dmg: float, jump_h: float, delay := 0.0, color := Color(1.0, 0.3, 0.15)) -> void:
	var ring := MeshInstance3D.new()
	var torus := TorusMesh.new()
	torus.inner_radius = 0.9
	torus.outer_radius = 1.0
	ring.mesh = torus
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = color
	ring.material_override = mat
	ring.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	get_parent().add_child(ring)
	ring.global_position = Vector3(global_position.x, 0.25, global_position.z)
	ring.visible = delay <= 0.0
	_waves.append({"node": ring, "t": -delay, "hit": {}, "center": ring.global_position,
		"r0": r0, "r1": r1, "dur": dur, "width": width, "dmg": dmg, "jump": jump_h})


func _update_shockwaves(delta: float) -> void:
	for w: Dictionary in _waves.duplicate():
		w["t"] = float(w["t"]) + delta
		var node := w["node"] as MeshInstance3D
		var t := float(w["t"])
		if t < 0.0:
			continue
		node.visible = true
		var radius := lerpf(float(w["r0"]), float(w["r1"]), clampf(t / float(w["dur"]), 0.0, 1.0))
		node.scale = Vector3(radius, 1.0, radius)
		# Candidats par requête de forme (disque), puis filtre sur la bande de l'anneau
		var half_w := float(w["width"]) * 0.5
		for hero in HitQuery.disc(get_world_3d(), w["center"], radius + half_w, HitQuery.LAYER_HERO):
			if (w["hit"] as Dictionary).has(hero.get_instance_id()):
				continue
			var off: Vector3 = hero.global_position - (w["center"] as Vector3)
			var flat := Vector2(off.x, off.z).length()
			if BossRules.ring_hits(flat, radius, half_w, hero.global_position.y, float(w["jump"])):
				if Combat.hit(hero, float(w["dmg"]), w["center"], 9.0, enemy_opts({"area": true, "tag": "shockwave"})) > 0:
					(w["hit"] as Dictionary)[hero.get_instance_id()] = true
		if t >= float(w["dur"]):
			node.queue_free()
			_waves.erase(w)
