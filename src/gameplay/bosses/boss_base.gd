extends "res://src/gameplay/enemies/enemy_base.gd"
## Base commune des boss (GDD Boss scriptés).
## Entrée en scène (invulnérable), choix d'attaque pondéré au hasard à graine (flux « boss », jamais 3 fois
## la même), préparation télégraphiée (≥ 0,5 s), phase active, récupération ; phase 2 à un seuil de PV
## (sans saut de phase) ; jamais interrompu : jauge de DÉSÉQUILIBRE → étourdi 3 s, dégâts subis ×1,25.
## Chaque boss remplit les crochets _on_windup_start, _windup_visual, _on_release, _active_tick, _boss_tick.

signal boss_health_changed(current: float, maximum: float)
signal stagger_changed(value: float, maximum: float)
signal phase_changed(phase: int)

enum State { INTRO, CHOOSE, WINDUP, ACTIVE, RECOVER, TRANSITION, STUNNED, REPOSITION }

signal staggered

const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")
const BossAttackSelector := preload("res://src/gameplay/bosses/boss_attack_selector.gd")
const BossPhases := preload("res://src/gameplay/bosses/boss_phases.gd")
const BossStagger := preload("res://src/gameplay/bosses/boss_stagger.gd")
const ShockwaveFx := preload("res://src/vfx/shockwave_fx.gd")
const BossImpactFx := preload("res://src/vfx/boss_impact_fx.gd")
const BossModel := preload("res://src/gameplay/bosses/boss_model.gd")
const BossAdaptive := preload("res://src/gameplay/bosses/boss_adaptive.gd")
const BossArmor := preload("res://src/gameplay/bosses/boss_armor.gd")
const BossPhasesScript := preload("res://src/gameplay/bosses/boss_phases.gd")

var phases: RefCounted
var stagger_gauge: RefCounted
## Armure adaptative à palier (boss final seulement, `bosses.json > armor`).
var boss_armor: RefCounted = BossArmor.new()
var selector: RefCounted
var phase_change_cfg := {}
var coop_cfg := {}
var selection_cfg := {}
var _last_stagger_sent := -1.0
var _state_ticks := 0
var _windup_ticks := 30
var _recover_override_ticks := -1
var _push_ticks_left := 0
## Ticks de combat actif (hors entrée, transition et étourdissement) : sert au changement de phase à durée fixe.
var _fight_ticks := 0

## Clé dans assets/data/bosses.json
@export var boss_id := "contremaitre"

var boss := {}
var stagger_cfg := {}
var state := State.INTRO
var phase: int:
	get: return int(phases.get("phase")) if phases else 1
	set(value):
		if phases:
			phases.set("phase", clampi(value, 1, phases.phase_count()))
var stagger: float:
	get: return float(stagger_gauge.get("value")) if stagger_gauge else 0.0
var _state_time: float:
	get: return float(_state_ticks) / float(BossRules.TICKS_PER_SECOND)
var _attack := ""
var _attack_cfg := {}
var _windup := 0.8
## Multiplicateur de dégâts du créneau (boss de 20:00 : ×1,4)
var damage_scale := 1.0
var arena_edge := 30.0
var _waves: Array = []
## Boss adaptatifs (GDD n° 13) : profils figés à l'apparition et à chaque phase, emplacement -> [{habit, share, force}].
var adaptive_profiles := {}


func _setup() -> void:
	var all := GameData.get_domain("bosses")
	boss = all.get(boss_id, {})
	stagger_cfg = all.get("stagger", {})
	selection_cfg = all.get("selection", {})
	selector = BossAttackSelector.new(boss.get("attacks", {}), selection_cfg)
	phase_change_cfg = all.get("phase_change", {})
	boss_armor = BossArmor.new(all.get("armor", {}))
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
	_boss_setup()
	_attach_model()


## Modèle 3D riggé et animé (bosses.json > <boss> > model ; modèles des boss, 2026-11-18) : remplace l'affichage des
## primitives de la scène ; le flash de dégâts et le liseré de préparation passent sur ses matériaux.
func _attach_model() -> void:
	var model_cfg: Dictionary = boss.get("model", {})
	if model_cfg.is_empty() or BossModel.scene_for(model_cfg) == null or body == null:
		return
	var holder := BossModel.new()
	holder.name = "Model"
	body.add_child(holder)
	_model_mats = holder.setup(self, model_cfg)
	if not _model_mats.is_empty():
		_rim = RimFlash.new(self, _model_mats)
		_rim.call("configure", GameData.get_domain("feedback").get("rim", {}))


## Couleur du liseré de préparation : celle du boss (model.telegraph), sinon celle des ennemis.
func _telegraph_color() -> Color:
	var color := str((boss.get("model", {}) as Dictionary).get("telegraph", ""))
	if color == "":
		return super._telegraph_color()
	return preload("res://src/core/danger_palette.gd").adapt(Color(color))   # mode daltonien (audit point 37)


func _ready() -> void:
	add_to_group("boss")
	super._ready()
	freeze_adaptive_profiles()
	health_bar.visible = false
	boss_health_changed.emit(health, max_health)


# --- Crochets à remplir ---------------------------------------------------------------------------

func _boss_setup() -> void:
	pass


## Peut-on lancer cette attaque maintenant ?
func _can_use(_attack_id: String, _dist: float) -> bool:
	return true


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
	var desired := Vector3.ZERO
	for tick in maxi(BossRules.to_ticks(delta), 1):
		desired = _tick_boss(1.0 / float(BossRules.TICKS_PER_SECOND))
	return desired


func finish_active(recover_override := -1.0) -> void:
	_recover_override_ticks = BossRules.to_ticks(recover_override) if recover_override >= 0.0 else -1
	_end_attack()


## F3 — tirage pondéré, poids ×0,5 pour la dernière attaque, jamais 3 fois de suite.
func _choose_attack(dist: float) -> void:
	var options: Array = selector.ready_attacks(phase, dist).filter(func(id: String) -> bool: return _can_use(id, dist))
	if options.is_empty():
		_attack = ""
		return
	var mults := adaptive_mults()
	var weights: Array = options.map(func(id: String) -> float: return selector.weight_of(id) * float(mults.get(id, 1.0)))
	var id := str(Rng.stream("boss").pick_weighted_values(options, weights))
	if float(mults.get(id, 1.0)) > 1.0:
		_announce_counter(id)
	_begin_attack(id)


# --- Boss adaptatifs (GDD Boss adaptatifs, n° 13) -------------------------------------------------------

## Observateur de la partie (null hors partie : boss scripté pur).
func adaptive_observer() -> Node:
	return get_tree().get_first_node_in_group("boss_observer") if is_inside_tree() else null


## Contres déclarés dans les données du boss : habitude -> attaque (vide : boss non adaptatif).
func adaptive_counters() -> Dictionary:
	return (boss.get("adaptive", {}) as Dictionary).get("counters", {})


## R3 : fige les profils des joueurs (apparition, changement de phase).
func freeze_adaptive_profiles() -> void:
	var obs := adaptive_observer()
	adaptive_profiles = obs.call("profiles") if obs != null and not adaptive_counters().is_empty() else {}


## Emplacement du héros visé (R8 : le contre vise le héros que le boss attaque ; 0 sans cible).
func _target_slot() -> int:
	if not has_target():
		return 0
	var obs := adaptive_observer()
	return int(obs.call("slot_of", _player)) if obs != null else 1


## F3 : multiplicateurs de poids (attaque -> 1 + force) pour le héros visé ; vide si aucune habitude.
func adaptive_mults() -> Dictionary:
	if adaptive_profiles.is_empty():
		return {}
	return BossAdaptive.weight_mults(adaptive_profiles.get(_target_slot(), []), adaptive_counters())


## R6 : l'attaque tirée contre une habitude → sous-titre, une fois par habitude.
func _announce_counter(attack_id: String) -> void:
	var obs := adaptive_observer()
	var slot := _target_slot()
	if obs == null:
		return
	var counters := adaptive_counters()
	for h: Dictionary in adaptive_profiles.get(slot, []):
		if str(counters.get(str(h["habit"]), "")) == attack_id:
			obs.call("announce", slot, str(h["habit"]), boss)


func _begin_attack(id: String) -> void:
	selector.record(id)
	_attack = id
	_attack_cfg = (boss.get("attacks", {}) as Dictionary)[id]
	_windup_ticks = BossRules.telegraph_ticks(float(_attack_cfg.get("windup", 0.7)),
			float(GameData.get_domain("bosses").get("min_telegraph", 0.5)))
	_windup = float(_windup_ticks) / float(BossRules.TICKS_PER_SECOND)
	Audio.play_boss_telegraph(boss_id, global_position)   # la sienne, jamais celle des monstres (2026-12-12)
	_on_windup_start(_attack)
	_enter(State.WINDUP)


func boss_damage(base: float) -> float:
	var rage := float(get_parent().call("rage_mult")) if get_parent().has_method("rage_mult") else 1.0
	return BossRules.scaled_damage(base, float(boss.get("damage_mult", 1.0)), damage_scale, rage)


# --- Dégâts reçus, phases, déséquilibre ------------------------------------------------------------

func is_invulnerable_now() -> bool:
	return state == State.INTRO or state == State.TRANSITION


## Étourdi : dégâts subis ×1,25 (appliqué avant l'armure par Combat.apply).
func incoming_multiplier(_packet: RefCounted) -> float:
	return float(stagger_gauge.call("taken_mult")) * _armor_mult()


## Armure adaptative : active seulement pour le boss final quand `armor.final_only` (données).
func _armor_mult() -> float:
	if not _armor_applies():
		return 1.0
	return float(boss_armor.call("damage_mult"))


func _armor_applies() -> bool:
	if not bool(boss_armor.get("enabled")):
		return false
	if not bool((GameData.get_domain("bosses").get("armor", {}) as Dictionary).get("final_only", true)):
		return true
	var wm := get_parent()
	return wm != null and "_boss_is_final" in wm and bool(wm.get("_boss_is_final"))


func _take_damage(dmg: float, packet: RefCounted) -> void:
	if is_dead:
		return
	# Déséquilibre d'abord : un coup qui remplit la jauge ET atteint un seuil étourdit, puis la phase change après
	var back := BossStagger.is_back_hit(forward(), global_position, packet.origin, float(stagger_gauge.get("back_angle_deg")))
	if bool(stagger_gauge.call("add_hit", str(packet.tag), back)):
		_cleanup_effects()
		_enter(State.STUNNED)
		Fx.ring(get_parent(), global_position, 3.0, Color(1.0, 0.85, 0.3, 0.9))
		staggered.emit()
	_emit_stagger()
	# Pas de saut de phase : les PV s'arrêtent au seuil, le reste est perdu
	var next_t: float = phases.call("next_threshold_hp", max_health)
	dmg = float(phases.call("clamp_damage", health, max_health, dmg))
	# Dégâts annoncés (chiffre, total de la partie, réseau) = PV réellement retirés : le reste du coup est perdu au seuil
	# (retour du test coop du 2026-12-03 : « 50 000 affichés, la barre bouge à peine »)
	packet.final_damage = mini(int(packet.final_damage), roundi(dmg))
	if dmg > 0.0:
		if _armor_applies():
			boss_armor.call("record", dmg, max_health)
		super._take_damage(dmg, packet)
		health_bar.visible = false  # la vie du boss est affichée en haut de l'écran (HUD), pas au-dessus de lui
	# Pendant l'Étourdi, un changement déjà en attente reste unique : le seuil suivant ne fait qu'arrêter les PV
	# (audit 2026-12-04 point 7 : une phase à la fois, jouée à la fin de l'Étourdi)
	if not is_dead and bool(phases.call("reached", health, max_health)):
		health = next_t
		if state == State.STUNNED:
			phases.set("pending", true)
		elif state != State.TRANSITION:
			_start_phase_change()
	boss_health_changed.emit(maxf(health, 0.0), max_health)




## Ajoute du déséquilibre hors coup direct (œuf brisé de la Mère-Crachat…). Remplit la jauge : Étourdi.
func add_stagger(amount: float) -> void:
	if is_dead or amount <= 0.0 or bool(stagger_gauge.call("is_stunned")) or is_invulnerable_now():
		return
	if bool(stagger_gauge.call("add_amount", amount)):
		_cleanup_effects()
		_enter(State.STUNNED)
		Fx.ring(get_parent(), global_position, 3.0, Color(1.0, 0.85, 0.3, 0.9))
		staggered.emit()
	_emit_stagger()


func _die(killed_by_hero := true) -> void:
	_cleanup_effects()
	for w: Dictionary in _waves:
		if is_instance_valid(w["node"]):
			(w["node"] as Node).queue_free()
	_waves.clear()
	super._die(killed_by_hero)




func _enter(s: State) -> void:
	state = s
	_state_ticks = 0
	if s == State.STUNNED and stagger_gauge and not stagger_gauge.is_stunned():
		stagger_gauge.stun_left = stagger_gauge.stun_ticks
	if s != State.WINDUP:
		set_glow(0.0)


func add_shake_to_heroes(amount: float) -> void:
	for node in get_tree().get_nodes_in_group("player"):
		if node.has_method("add_shake"):
			node.call("add_shake", amount)


# --- Onde de choc en anneau (à sauter) ----------------------------------------------------------------

## Anneau qui s'étend de r0 à r1 en `dur` s ; touche une fois les héros AU SOL dans sa bande.
## `sig` = signature de matière de la vague (`feedback.json > boss_impacts > signatures`, celle du boss si vide) ;
## `feel` = attaque dont le son et la secousse (`boss_impacts > attacks > <boss>.<feel>`) partent avec la vague.
## `color` n'est plus lu (gardé pour les appels existants) : la matière vient de la signature.
func spawn_shockwave(r0: float, r1: float, dur: float, width: float, dmg: float, jump_h: float, delay := 0.0,
		_color := Color(1.0, 0.3, 0.15), sig := "", feel := "") -> void:
	var look := sig if sig != "" else BossImpactFx.signature_name(boss_id)
	var center := Vector3(global_position.x, 0.25, global_position.z)
	# Vague de pierre qui soulève le sol (ShockwaveFx), créée quand son délai expire (audit 2026-12-13 P1-12) : crête de
	# la largeur EXACTE de la bande touchée, un peu sous la hauteur de saut qui l'évite
	_waves.append({"node": null, "t": -delay, "hit": {}, "center": center, "sig": look, "feel": feel,
		"r0": r0, "r1": r1, "dur": dur, "width": width, "dmg": dmg, "jump": jump_h})


func _update_shockwaves(delta: float) -> void:
	for w: Dictionary in _waves.duplicate():
		w["t"] = float(w["t"]) + delta
		var t := float(w["t"])
		if t < 0.0:
			continue
		if w["node"] == null:
			var c: Vector3 = w["center"]
			var h := float(w["jump"]) * 0.9
			# Rejouée chez l'invité par ses paramètres (événement « shock »), secousse et son compris
			w["node"] = ShockwaveFx.make(get_parent(), c, float(w["r1"]), float(w["width"]), h, str(w["sig"]),
					["shock", [Vector3(c.x, 0.0, c.z), float(w["r0"]), float(w["r1"]), float(w["dur"]), float(w["width"]), h,
					str(w["sig"]), 0.0, str(w["feel"]), boss_id]])
			if str(w["feel"]) != "":
				BossImpactFx.feel(get_parent(), c, boss_id, str(w["feel"]))
		var node := w["node"] as MeshInstance3D
		var k := clampf(t / float(w["dur"]), 0.0, 1.0)
		var radius := lerpf(float(w["r0"]), float(w["r1"]), k)
		ShockwaveFx.advance(node, radius, k, delta)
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
			# Elle ne frappe plus : elle retombe en poussière (sans dégâts), au lieu de s'effacer en frappant encore
			ShockwaveFx.retire(node)
			_waves.erase(w)


func _end_attack() -> void:
	var chain: Dictionary = _attack_cfg.get("chain", {})
	if not chain.is_empty() and phase >= int(chain.get("min_phase", 1)) and _recover_override_ticks < 0 \
			and (boss.get("attacks", {}) as Dictionary).has(str(chain.get("attack", ""))):
		var next_id := str(chain["attack"])
		_begin_attack(next_id)
		return
	_enter(State.RECOVER)


func hero_count() -> int:
	if is_instance_valid(match_context) and match_context.has_method("heroes"):
		return maxi((match_context.call("heroes") as Array).size(), 1)
	return maxi(living_heroes().size(), 1) if is_inside_tree() else 1


## Phase à durée fixe du boss final (`bosses.json > phase_timer`) : après `seconds` de combat actif par phase, la
## phase suivante démarre même si les PV n'ont pas atteint le seuil. Le changement attend un état sûr (choix, repos).
func _tick_phase_timer() -> void:
	var cfg: Dictionary = GameData.get_domain("bosses").get("phase_timer", {})
	if not bool(cfg.get("enabled", false)) or is_dead:
		return
	if state in [State.INTRO, State.TRANSITION, State.STUNNED]:
		return
	_fight_ticks += 1
	if bool(cfg.get("final_only", true)) and not _is_final_boss():
		return
	if state not in [State.CHOOSE, State.REPOSITION, State.RECOVER]:
		return
	if BossPhasesScript.time_due(_fight_ticks, phase, BossRules.to_ticks(float(cfg.get("seconds", 75.0))), int(phases.call("phase_count"))):
		_start_phase_change()


func _is_final_boss() -> bool:
	var wm := get_parent()
	return wm != null and "_boss_is_final" in wm and bool(wm.get("_boss_is_final"))


func _start_phase_change() -> void:
	phases.call("advance")
	_cleanup_effects()
	_enter(State.TRANSITION)
	add_shake_to_heroes(0.8)
	_push_ticks_left = BossRules.to_ticks(float(phase_change_cfg.get("push_time", 0.3)))
	Fx.ring(get_parent(), global_position, float(phase_change_cfg.get("push_radius", 8.0)), Color(1.0, 0.85, 0.6, 0.8))
	freeze_adaptive_profiles()   # GDD Boss adaptatifs R3 : profil recalculé à chaque phase
	_on_phase_changed(phase)
	phase_changed.emit(phase)


func _update_phase_push(delta: float) -> void:
	if _push_ticks_left <= 0:
		return
	_push_ticks_left -= 1
	var radius := float(phase_change_cfg.get("push_radius", 8.0))
	var speed := float(phase_change_cfg.get("push_speed", 14.0))
	for hero_node in living_heroes():
		var hero := hero_node as Node3D
		var away := hero.global_position - global_position
		away.y = 0.0
		if away.length() <= radius and away.length() > 0.01:
			var motion := away.normalized() * speed * delta
			if hero is CharacterBody3D:
				(hero as CharacterBody3D).move_and_collide(motion)
			else:
				hero.global_position += motion


func _emit_stagger() -> void:
	var v := stagger
	if not is_equal_approx(v, _last_stagger_sent):
		_last_stagger_sent = v
		stagger_changed.emit(v, float(stagger_gauge.get("threshold")))


func _tick_boss(delta: float) -> Vector3:
	# Autorité serveur (ADR-0006) : un client ne décide rien et ne tire aucun hasard de boss
	if not Rng.is_authority():
		return Vector3.ZERO
	_state_ticks += 1
	selector.tick()
	boss_armor.call("tick")
	_tick_phase_timer()
	var stun_over := bool(stagger_gauge.call("tick", state not in [State.WINDUP, State.ACTIVE]))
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
			else:
				face(to_player, delta)   # l'entrée en scène se joue face au héros, pas de dos (modèles 2026-11-18)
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
			_choose_attack(dist)
			if _attack == "":
				_enter(State.REPOSITION)
				return _idle_move(to_player, dist)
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
