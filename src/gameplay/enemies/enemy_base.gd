extends CharacterBody3D
## Base commune à tous les ennemis (GDD IA ennemie) : vie, armure, recul, flash, barre de vie,
## Élites et affixes, ciblage, préparations télégraphiées, mort.
## Chaque type hérite de ce script et remplit _setup() et _think(). Valeurs : assets/data/enemies.json.

const Rng := preload("res://src/core/rng.gd")
const Fx := preload("res://src/core/fx.gd")
const GameData := preload("res://src/core/game_data.gd")
const XpGemScript := preload("res://src/gameplay/progression/xp_gem.gd")
const HazardScript := preload("res://src/gameplay/enemies/hazard.gd")
const StatCatalog := preload("res://src/gameplay/stats/stat_catalog.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const HitQuery := preload("res://src/gameplay/combat/hit_query.gd")

const EnemyPhases := preload("res://src/gameplay/enemies/enemy_phases.gd")
const Telegraph := preload("res://src/gameplay/enemies/telegraph.gd")
const DebordementRules := preload("res://src/gameplay/pvp/debordement_rules.gd")
const RimFlash := preload("res://src/vfx/rim_flash.gd")
const HitFlashCurve := preload("res://src/vfx/hit_flash_curve.gd")
const HitSquash := preload("res://src/vfx/hit_squash.gd")
const FlashGate := preload("res://src/core/feedback/flash_gate.gd")
const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const EliteRules := preload("res://src/gameplay/enemies/elite_rules.gd")
const Separation := preload("res://src/gameplay/enemies/separation.gd")
const EnemyRulesScript := preload("res://src/gameplay/enemies/enemy_rules.gd")
const WallSlamFx := preload("res://src/vfx/wall_slam_fx.gd")
const Phase := EnemyPhases.Phase

signal ai_phase_changed(phase: int, tick: int)
signal interrupted(enemy: Node3D)
## Projeté contre le décor et étourdi (`enemies.json > ai > wall_slam`) : `at` = point de contact, `source` = le héros
## dont le coup a projeté l'ennemi. Émis par le serveur seulement.
signal wall_slammed(enemy: Node3D, at: Vector3, source: Node3D)

static var profile_ai := false
static var profile_usec := 0
static var _grid_frame := -1
static var _grid := {}
static var _heroes_frame := -1
static var _heroes_ctx := 0
static var _heroes_cache: Array = []
static var _slots_cache: PackedInt32Array = PackedInt32Array()

var damage_type := "physique"
var match_context: Node
var killer: Node3D
var last_pusher: Node3D
## Origine et poids du dernier coup reçu (présentation seule : mise en scène de la mort, crowd_variety.gd).
var last_hit_origin := Vector3.ZERO
var last_hit_heavy := false
var last_push_at := -INF
var _selector := TargetSelector.new()
## Valeurs de `state` (boss) pendant lesquelles la cible est verrouillée (vide : jamais).
var _target_lock_states: Array = []
var ai_cfg := {}
var ai_phase: int = Phase.SPAWN
var phase_time := 0.0
var phase_start_tick := 0
var ticks_alive := 0
var _stun_left := 0.0
var _spawn_time := 0.3
var _decision_interval := 3
var _sep_dist := 1.2
var _sep_gain := 12.0
var _sep_look := 1.25
var _sep_aways := PackedVector3Array()
var _sep_push := Vector3.ZERO
var _sep_ready := false
## Contournement d'un obstacle (voir _skirt_obstacles) : côté (−1, +1), normale de la face longée, ticks restants
var _skirt_side := 1.0
var _skirt_normal := Vector3.ZERO
var _skirt_left := 0
var _skirt_quiet := 1000
var _sep_cell := 2.4
var _out_y := -5.0
var _out_delay := 1.0
var _below_arena_time := 0.0
## Projection contre le décor : réglages (`ai.wall_slam`), vrai tant que le recul d'un coup de héros assez fort peut
## encore étourdir l'ennemi s'il heurte un mur ou un obstacle, et repère d'étourdissement affiché au-dessus de lui.
var _slam_cfg := {}
var _slam_armed := false
var _stun_mark: Node3D

signal died(enemy: Node3D)

## Identifiant dans enemies.json
@export var enemy_id := "faucheur"
const PaintedLook := preload("res://src/core/painted_look.gd")
## Teintes de corps : la couleur rappelle la famille de danger, la forme dit le rôle
const BODY_COLORS := {
	"faucheur": Color(0.40, 0.13, 0.10), "tireur": Color(0.22, 0.38, 0.15),
	"petard": Color(0.55, 0.28, 0.08), "tank": Color(0.20, 0.23, 0.29), "fissureur": Color(0.20, 0.18, 0.17),
	"soigneur": Color(0.21, 0.23, 0.27), "volant": Color(0.17, 0.14, 0.15),
}
@export var turn_speed := 10.0

## Réglés par le gestionnaire de vagues AVANT l'apparition
var health_multiplier := 1.0
## Multiplicateur des dégâts infligés (montée par vague F8 × difficulté), posé par le directeur de vagues.
## Il passe dans `damage_stat` de chaque coup : les boss, apparus hors vague, restent à 1.
var wave_damage_scale := 1.0
var is_elite := false
var affix := ""
## Second affixe d'un Élite en coop à 3 joueurs ou plus (GDD Multijoueur PVE V5), "" sinon. Posé par les Vagues.
var affix2 := ""

@onready var body: Node3D = $Body
@onready var mesh: MeshInstance3D = $Body/Mesh
@onready var health_bar: Node3D = $HealthBar3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var data := {}
var max_health := 30.0
var move_speed := 4.0
var damage := 15.0
## Bloc de stats propre à cet ennemi (ADR-0008) : seul le serveur le modifie, par add_modifier.
var stat_block: RefCounted
## Points d'armure (lus dans le bloc)
var armor: float:
	get: return stat_block.get_stat(&"armor") if stat_block else 0.0
var xp_value := 1
## Palier de valeur des gemmes (1/2/3 selon le temps de partie), posé par le directeur de vagues avant l'entrée dans l'arbre
var xp_scale := 1.0
var health := 0.0
## PV rendus à cet ennemi par les Soigneurs depuis son apparition (plafond par cible, soigneur.gd). Hôte seulement.
var healed_total := 0.0
var is_dead := false
## Audit 2026-12-04 point 57 : faux si l'ennemi est mort sans héros (chute hors de l'arène) ; lu par WaveManager.
var died_by_hero := true
## Résistance au recul (0 = recul complet, 1 = aucun recul)
var knockback_resist: float:
	get: return stat_block.get_stat(&"knockback_resist") if stat_block else 0.0

var _visual_scale := 1.0
var _prep_mult := 1.0
var _knockback := Vector3.ZERO
var _mat: StandardMaterial3D
var _base_color := Color.WHITE
## Matériaux du modèle 3D (vide tant que l'ennemi est en primitives) et intensité d'alerte courante
var _model_mats: Array = []
var _glow := 0.0
## Liseré lumineux du modèle (coup reçu, préparation d'attaque) : présentation seulement (visuels du combat 2026-11-15)
var _rim: RefCounted
var _squash_tween: Tween
var _squash_amount := 0.0
## Écrasement appliqué en ce moment (ampleur a) et facteur du pop d'apparition (0.1 → 1) : body.scale = leur produit
var _squash_now := 0.0
var _pop_k := 1.0
var _pop_tween: Tween
## Position au début du tick précédent (pour les capsules balayées : bond, charge)
var prev_pos := Vector3.ZERO
var _player: Node3D
var _all_data := {}
## Multiplicateur de gravité en l'air (audit, point 52) : `enemies.json > ai > gravity_multiplier`.
var gravity_multiplier := 2.0


func _ready() -> void:
	add_to_group("enemy")
	# Volants (volant.gd, 2026-12-17) : un ennemi au sol ne bute pas contre eux, ils le survolent
	for f: Node in get_tree().get_nodes_in_group(&"flying"):
		if f != self and f is PhysicsBody3D:
			add_collision_exception_with(f)
	_all_data = GameData.get_domain("enemies")
	data = (_all_data.get("types", {}) as Dictionary).get(enemy_id, {})
	ai_cfg = _all_data.get("ai", {})
	_spawn_time = float(ai_cfg.get("spawn_time", 0.3))
	_decision_interval = int(ai_cfg.get("decision_interval", 3))
	_sep_dist = float(ai_cfg.get("separation_distance", 1.2))
	_sep_gain = float(ai_cfg.get("separation_gain", 12.0))
	_sep_look = float(ai_cfg.get("separation_lookahead", 1.25))
	_sep_cell = float(ai_cfg.get("separation_cell", 2.4))
	_out_y = float(ai_cfg.get("out_of_arena_y", -5.0))
	gravity_multiplier = float(ai_cfg.get("gravity_multiplier", gravity_multiplier))
	_out_delay = float(ai_cfg.get("out_of_arena_delay", 1.0))
	_slam_cfg = ai_cfg.get("wall_slam", {})
	# Repère « sonné » : suit la phase, qu'elle soit décidée ici (serveur) ou reçue de l'hôte (invité, replica_world)
	ai_phase_changed.connect(_update_stun_mark)
	_selector.configure(ai_cfg.get("targeting", {}))
	_configure_targeting_profile()
	if match_context == null:
		match_context = _find_match_context()
	damage_type = str(data.get("damage_type", "physique"))
	max_health = float(data.get("health", 30.0))
	move_speed = float(data.get("speed", 4.0))
	damage = float(data.get("damage", 10.0))
	xp_value = roundi(float(data.get("xp", 1)) * xp_scale)
	stat_block = StatCatalog.create_block({"max_health": max_health, "armor": float(data.get("armor", 0.0)),
			"knockback_resist": float(data.get("knockback_resist", 0.0))})
	# Matériau propre à cet ennemi, pour qu'il clignote seul
	_mat = (mesh.get_surface_override_material(0) as StandardMaterial3D).duplicate()
	mesh.set_surface_override_material(0, _mat)
	# Couleur de corps par type (bible artistique §3, §4) + rendu « peint » avec contour
	if not is_in_group("boss"):
		_mat.albedo_color = BODY_COLORS.get(enemy_id, _mat.albedo_color)
	PaintedLook.stylize_material(_mat, {"outline": 0.03, "rim": 0.3, "rim_tint": 0.2})
	_base_color = _mat.albedo_color
	if not is_in_group("boss"):
		_model_mats = preload("res://src/gameplay/enemies/enemy_shapes.gd").decorate(self, _mat)
		if not _model_mats.is_empty():
			_rim = RimFlash.new(self, _model_mats)
			_rim.call("configure", GameData.get_domain("feedback").get("rim", {}))
	if is_elite:
		_make_elite()
	# Croissance par vague et Élite : un modificateur multiplicatif étiqueté, comme les autres
	stat_block.add_modifier(&"max_health", "mult", health_multiplier, "wave_growth")
	max_health = stat_block.get_stat(&"max_health")
	health = max_health
	_player = _find_target()
	_setup()
	# Mutateurs de partie (GDD Mutateurs R4) : modificateurs posés à l'apparition par le serveur
	if match_context != null and match_context.has_method("apply_mutators_to_enemy"):
		match_context.call("apply_mutators_to_enemy", self)
	phase_start_tick = Engine.get_physics_frames()
	if not _uses_skeleton():
		ai_phase = Phase.MOVE
	# Apparition : petit "pop"
	# (revue 2026-12-03) : le pop pilote un facteur, composé avec l'écrasement par _apply_body_scale
	_set_pop(0.1)
	_pop_tween = create_tween()
	_pop_tween.tween_method(_set_pop, 0.1, 1.0, 0.3).set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _make_elite() -> void:
	# F3 : valeurs calculées par la règle pure (PV via le modificateur de vague ci-dessous)
	var elite: Dictionary = _all_data.get("elite", {})
	var stats := EliteRules.elite_stats(data, elite, 1.0)
	# Mini-boss envoyé du Débordement (`wave_manager.gd > _tag_versus_enemy`) : plus grand qu'une Élite
	_visual_scale = float(stats["scale"]) * float(get_meta("visual_scale_mult", 1.0))
	health_multiplier *= float(elite.get("health_mult", 5.0))
	damage = float(stats["damage"])
	xp_value *= int(elite.get("xp_mult", 8))
	var extra_resist := float(stats["knockback_resist"]) - knockback_resist
	if extra_resist > 0.0:
		stat_block.add_modifier(&"knockback_resist", "flat", extra_resist, "elite")
	# Audit point 16 : l'Élite garde la teinte de son type (bible §4, le rouge est réservé au corps à corps) ;
	# il est signalé par sa taille et un liseré neutre blanc-argent (enemies.json > elite > visual)
	var visual: Dictionary = elite.get("visual", {})
	var rim := float(visual.get("rim", 0.9))
	var rim_tint := float(visual.get("rim_tint", 0.0))
	for material: BaseMaterial3D in [_mat] + _model_mats:
		material.rim_enabled = true
		material.rim = rim
		material.rim_tint = rim_tint
	var shape_node := $CollisionShape3D as CollisionShape3D
	var shape := shape_node.shape.duplicate() as Shape3D
	if shape is CapsuleShape3D:
		(shape as CapsuleShape3D).radius *= _visual_scale
		(shape as CapsuleShape3D).height *= _visual_scale
	elif shape is BoxShape3D:
		(shape as BoxShape3D).size *= _visual_scale
	elif shape is SphereShape3D:
		(shape as SphereShape3D).radius *= _visual_scale
	shape_node.shape = shape
	shape_node.position.y *= _visual_scale
	health_bar.position.y *= _visual_scale
	health_bar.scale = Vector3.ONE * 1.6
	if health_bar.has_method("set_elite"):
		health_bar.call("set_elite", true)  # GDD HUD R3 : un Élite a toujours sa barre
	_apply_affix()


func _apply_affix() -> void:
	var affixes: Dictionary = (_all_data.get("elite", {}) as Dictionary).get("affixes", {})
	# Exactement un affixe (R8) : si les Vagues n'en ont pas donné, tirage dans le flux « spawns »
	affix = EliteRules.ensure_affix(is_elite, affix, affixes,
			Rng.stream("spawns") if Rng.get_state() == Rng.State.SEEDED and Rng.is_authority() else null)
	if affix == "":
		return
	# Coop à 3 joueurs ou plus (GDD Multijoueur PVE V5) : un second affixe, connu et différent du premier
	if not is_elite or affix2 == affix or not affixes.has(affix2):
		affix2 = ""
	var labels: Array[String] = []
	for id: String in [affix, affix2]:
		if id == "":
			continue
		var a: Dictionary = affixes[id]
		match id:
			"rapide":
				move_speed *= float(a.get("speed_mult", 1.35))
				_prep_mult = float(a.get("prep_mult", 0.85))
			"blinde":
				stat_block.add_modifier(&"armor", "flat", float(a.get("armor", 50)), "affix:blinde")
		labels.append(str(a.get("label", id)).to_upper())
	if bool(get_meta("pvp_miniboss", false)):
		labels.push_front(tr("pvp.send.miniboss").to_upper())
	var label := Label3D.new()
	label.text = " · ".join(labels)
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.pixel_size = 0.01
	label.font_size = 36
	label.outline_size = 10
	label.modulate = _affix_color()
	label.position = health_bar.position + Vector3(0.0, 0.35, 0.0)
	add_child(label)


## Vrai si l'ennemi porte l'affixe `id` (premier ou second, GDD Multijoueur PVE V5).
func has_affix(id: String) -> bool:
	return id != "" and (affix == id or affix2 == id)


func _affix_color() -> Color:
	match affix:
		"rapide": return Color(1.0, 1.0, 0.6)
		"blinde": return Color(0.75, 0.8, 0.9)
		"incendiaire": return Color(1.0, 0.55, 0.15)
		"instable": return Color(0.35, 0.7, 1.0)
	return Color.WHITE


func _physics_process(delta: float) -> void:
	if is_dead:
		return
	if not Rng.is_authority():
		return  # ADR-0006 : un client ne décide rien ; il affiche l'état reçu du serveur
	var t0 := Time.get_ticks_usec() if profile_ai else 0
	if not is_on_floor():
		velocity.y -= gravity * gravity_multiplier * delta
	phase_time += delta
	if (is_decision_tick() and not is_target_locked()) or not has_target():
		_player = _find_target()
	_knockback = _knockback.move_toward(Vector3.ZERO, 30.0 * delta)
	var desired := Vector3.ZERO
	match ai_phase:
		Phase.SPAWN:
			if phase_time >= _spawn_time:
				set_phase(Phase.MOVE)
		Phase.STUNNED:
			_stun_left -= delta
			if _stun_left <= 0.0:
				set_phase(Phase.MOVE)
		_:
			if _uses_skeleton() and not has_target():
				desired = _no_target(delta)
			else:
				desired = _think(delta)
	if _uses_skeleton():
		desired = _separate(desired)
		# Contournement seulement en déplacement : un bond ou une charge doit suivre l'axe annoncé par le télégraphe
		if ai_phase == Phase.MOVE:
			desired = _skirt_obstacles(desired)
		else:
			_skirt_left = 0
	velocity.x = desired.x + _knockback.x
	velocity.z = desired.z + _knockback.z
	if profile_ai:
		profile_usec += Time.get_ticks_usec() - t0
	var before := global_position
	var push := _knockback
	move_and_slide()
	prev_pos = before
	if _slam_armed:
		_check_wall_slam(push)
	ticks_alive += 1
	_check_out_of_arena(delta)


# --- À remplir par chaque type d'ennemi ---------------------------------------

func _setup() -> void:
	pass


## Renvoie la vitesse horizontale voulue pour cette frame
func _think(_delta: float) -> Vector3:
	return Vector3.ZERO


## Appelé quand un coup ne tue pas. effective_knockback = recul après résistance.
func _on_hit(_effective_knockback: float) -> void:
	pass


## Appelé quand une attaque du type touche ou se déclenche (pour l'affixe Incendiaire)
func on_attack_performed(at: Vector3) -> void:
	if not has_affix("incendiaire"):
		return
	var a: Dictionary = (_all_data["elite"]["affixes"] as Dictionary).get("incendiaire", {})
	var pool := HazardScript.new() as Node3D
	pool.set("radius", float(a.get("pool_radius", 1.5)))
	pool.set("warn_time", float(a.get("pool_warn", 0.3)))
	pool.set("duration", float(a.get("pool_duration", 3.0)))
	pool.set("dps", float(a.get("pool_dps", 6.0)) * wave_damage_scale)
	pool.set("tick_interval", float(a.get("pool_tick", 0.5)))
	pool.set("damage_type", str(a.get("damage_type", "feu")))
	pool.set("color", Color(1.0, 0.5, 0.1))
	get_parent().add_child(pool)
	pool.global_position = Vector3(at.x, 0.05, at.z)


# --- Outils communs ------------------------------------------------------------

## Réglages de ciblage propres aux Élites (`enemies.json > elite.targeting`) et aux boss (`bosses.json > targeting`),
## posés par-dessus `ai.targeting` (GDD IA ennemie F1 ; menace par les dégâts, décision de Juan David du 2026-11-22).
## Boss : `lock_states` = noms d'états de leur machine (`State` du script) pendant lesquels la cible ne change pas.
func _configure_targeting_profile() -> void:
	if is_elite:
		_selector.configure((_all_data.get("elite", {}) as Dictionary).get("targeting", {}))
	if is_in_group("boss"):
		var boss_targeting: Dictionary = GameData.get_domain("bosses").get("targeting", {})
		_selector.configure(boss_targeting)
		_target_lock_states = state_values(get_script(), boss_targeting.get("lock_states", []))


## Valeurs de l'enum `State` d'un script (ou de ses scripts parents) pour les noms donnés ; noms inconnus ignorés.
## Exemple : boss (enum State { INTRO, CHOOSE, WINDUP, ACTIVE… }), ["WINDUP", "ACTIVE"] → [2, 3].
static func state_values(script: Script, names: Array) -> Array:
	var out: Array = []
	var s := script
	while s != null:
		var states: Variant = s.get_script_constant_map().get("State")
		if states is Dictionary:
			for n: Variant in names:
				if (states as Dictionary).has(str(n)):
					out.append(int((states as Dictionary)[str(n)]))
			return out
		s = s.get_base_script()
	return out


## Vrai pendant une attaque engagée (boss : de la préparation à la fin de l'attaque) : la cible ne change pas, sauf si
## elle n'est plus ciblable (GDD Multijoueur PVE B4, décision du 2026-11-22). Toujours faux pour les autres ennemis.
func is_target_locked() -> bool:
	return not _target_lock_states.is_empty() and _target_lock_states.has(int(get("state")))


## Héros vivant le plus proche (préparé pour plusieurs héros)
func _find_target() -> Node3D:
	var heroes := living_heroes()
	var candidates: Array = []
	var by_key := {}
	for i in heroes.size():
		if not is_instance_valid(heroes[i]):
			continue
		var hero := heroes[i] as Node3D
		var to := hero.global_position - global_position
		to.y = 0.0
		var key := hero.get_instance_id()
		by_key[key] = hero
		candidates.append({"key": key, "slot": _slots_cache[i], "distance": to.length(),
				"targetable": not bool(hero.get("_dead")) and _in_my_zone(hero) \
						and not (hero.has_method("is_targetable_by_monsters") and not bool(hero.call("is_targetable_by_monsters"))),
				"guarding": hero.has_method("is_guarding") and bool(hero.call("is_guarding"))})
	var picked := _selector.pick(candidates, ai_clock())
	return by_key.get(picked) as Node3D if picked != -1 else null


## Débordement (PvP, GDD multijoueur-pvp.md D2 R3) : un monstre qui porte la méta `pvp_zone` ne vise que les héros présents
## dans sa moitié (défenseurs et envahisseurs). Toujours vrai hors Débordement.
func _in_my_zone(hero: Node3D) -> bool:
	if not has_meta("pvp_zone"):
		return true
	var director := get_tree().get_first_node_in_group(&"pvp_director")
	if director == null:
		return true
	return DebordementRules.zone_of(hero.global_position, director.get("layout")) == str(get_meta("pvp_zone"))


func player_offset() -> Vector3:
	if not is_instance_valid(_player) or bool(_player.get("_dead")):
		return Vector3.ZERO
	var to := _player.global_position - global_position
	to.y = 0.0
	return to


func has_target() -> bool:
	return is_instance_valid(_player) and not bool(_player.get("_dead"))


## Durée de préparation (F2) : variation à graine ±15 %, jamais sous 0,4 s.
func prep_time(base: float) -> float:
	var jitter := float(_all_data.get("prep_jitter", 0.15))
	var u := Rng.stream("enemy_ai").range_f(-jitter, jitter)
	return Telegraph.prep_duration(base, _prep_mult, u, float(_all_data.get("min_telegraph", 0.4)))


func face(dir: Vector3, delta: float) -> void:
	if dir.length() < 0.1:
		return
	var target_yaw := atan2(-dir.x, -dir.z)
	body.rotation.y = lerp_angle(body.rotation.y, target_yaw, 1.0 - exp(-turn_speed * delta))


func forward() -> Vector3:
	return -body.global_basis.z


## Options communes des coups ennemis.
func enemy_opts(extra: Dictionary = {}) -> Dictionary:
	var o := {"source": self, "team": "enemy", "type": damage_type, "damage_stat": wave_damage_scale}
	o.merge(extra, true)
	return o


func hit_player(amount: float, knockback: float) -> void:
	if has_target():
		Combat.hit(_player, amount, global_position, knockback, enemy_opts())


## Touche les héros croisés par une capsule balayée de `from` à `to` (bond, charge). Renvoie les dégâts du 1er touché.
func sweep_heroes(from: Vector3, to: Vector3, radius: float, amount: float, knockback: float) -> int:
	var lift := Vector3(0.0, 0.9, 0.0)
	for hero in HitQuery.sweep(get_world_3d(), from + lift, to + lift, radius, HitQuery.LAYER_HERO, [self]):
		var landed := Combat.hit(hero, amount, global_position, knockback, enemy_opts())
		if landed > 0:
			return landed
	return 0


## Dégâts de zone sur tous les héros (et optionnellement les ennemis) dans un rayon.
func blast(center: Vector3, radius: float, amount: float, hurt_enemies: bool, knockback := 8.0,
		credit: Node3D = null, type := "") -> void:
	var t := type if type != "" else damage_type
	var world := get_world_3d()
	# Débordement (GDD multijoueur-pvp.md D5, CA-P13) : l'explosion d'un monstre ENVOYÉ épargne l'équipe qui l'a envoyé
	var sender := str(get_meta("pvp_sent_by", ""))
	for hero in HitQuery.disc(world, center, radius, HitQuery.LAYER_HERO, [self]):
		if sender != "" and str(hero.get("pvp_team")) == sender:
			continue
		Combat.hit(hero, amount, center, knockback, enemy_opts({"area": true, "type": t}))
	if hurt_enemies:
		var src: Node = credit if is_instance_valid(credit) else self
		for enemy in HitQuery.disc(world, center, radius, HitQuery.LAYER_ENEMY, [self]):
			# En PvP la requête « ennemis » voit aussi les héros (`HitQuery.pvp_active`) : ceux de l'envoyeur restent épargnés
			if sender != "" and str(enemy.get("pvp_team")) == sender:
				continue
			Combat.hit(enemy, amount, center, knockback,
					enemy_opts({"area": true, "friendly_fire": true, "type": t, "source": src, "tag": "blast",
					"damage_stat": 1.0}))  # la montée des dégâts ne vise que les héros


func set_glow(amount: float) -> void:
	_glow = amount
	_mat.emission_energy_multiplier = amount
	# Préparation d'attaque : le liseré prend la couleur du télégraphe et le corps ne s'allume presque plus (avant le
	# 2026-11-15, tout le modèle devenait un aplat rouge qui effaçait sa silhouette peinte)
	var rim: Dictionary = _rim_cfg()
	var body_mix := float(rim.get("telegraph_body_mix", 0.35)) if _rim != null else 0.35
	for m: BaseMaterial3D in _model_mats:
		m.emission_enabled = true
		# Détails lumineux au repos (détails chauds du Tank, PaintedLook.GLOW_META) : ils se rallument à la fin de l'alerte
		var rest := float(m.get_meta(PaintedLook.GLOW_META, 0.0))
		m.emission = _mat.emission if amount > 0.0 or rest <= 0.0 else Color.BLACK
		m.emission_energy_multiplier = amount * body_mix if amount > 0.0 else rest
	if _rim != null:
		_rim.call("hold", _telegraph_color(), amount * float(rim.get("telegraph_per_glow", 0.45)))


## Réglages du liseré (feedback.json > rim).
func _rim_cfg() -> Dictionary:
	return GameData.get_domain("feedback").get("rim", {})


## Couleur sémantique du télégraphe de ce type (feedback.json > telegraph > colors), adaptée au mode daltonien
## des options (`DangerPalette`, audit point 37).
func _telegraph_color() -> Color:
	var colors: Dictionary = (GameData.get_domain("feedback").get("telegraph", {}) as Dictionary).get("colors", {})
	return preload("res://src/core/danger_palette.gd").adapt(Color(str(colors.get(enemy_id, "#E0331F"))))


## Profil lu par Combat.apply (armure en points, résistances par type).
func combat_profile() -> Dictionary:
	return {"armor": armor, "resist": data.get("resist", {}), "invulnerable": is_invulnerable_now(),
			"dead": is_dead, "team": "enemy"}


## Peut être surchargé (boss en entrée de scène, ennemi intouchable…)
func is_invulnerable_now() -> bool:
	return false


## Multiplicateur appliqué au dégât brut avant armure (bouclier du Tank, étourdissement des boss).
func incoming_multiplier(_packet: RefCounted) -> float:
	return 1.0


## Appelé par Combat.apply avec les dégâts finaux.
func on_damage(final: int, packet: RefCounted) -> void:
	_take_damage(float(final), packet)


func pull_toward(center: Vector3, strength: float) -> void:
	if is_dead or is_in_group("boss"):
		return
	var toward := center - global_position
	toward.y = 0.0
	_knockback = toward.normalized() * strength * (1.0 - knockback_resist)


func _take_damage(dmg: float, packet: RefCounted) -> void:
	if is_dead:
		return
	var src: Node = packet.source
	if is_instance_valid(src) and src.is_in_group("player"):
		_selector.record_hit(src.get_instance_id(), ai_clock(), dmg)  # F1 : « celui qui frappe attire »
		killer = src as Node3D
		if packet.knockback > 0.0:
			last_pusher = src as Node3D
			last_push_at = ai_clock()
	health -= dmg
	health_bar.call("set_ratio", health / max_health)
	var origin: Vector3 = packet.origin
	last_hit_origin = origin
	last_hit_heavy = bool(packet.is_crit) or bool(packet.empowered)
	var dir := global_position - origin
	dir.y = 0.0
	var effective: float = packet.knockback * (1.0 - knockback_resist)
	_knockback = dir.normalized() * effective
	_slam_armed = can_wall_stun() and dir.length_squared() > 0.0001 and EnemyRulesScript.wall_slam_arms(_slam_cfg,
			effective, is_instance_valid(src) and src.is_in_group("player"))
	_flash(bool(packet.is_crit))
	play_hit_squash(packet)
	if health <= 0.0:
		_die(true)
		return
	# R7 : un coup puissant annule la préparation (jamais un Élite, jamais une préparation non interruptible)
	if _uses_skeleton() and Telegraph.interrupts(ai_phase == Phase.WINDUP, packet.knockback, knockback_resist, is_elite,
			bool(data.get("interruptible", true)), float(ai_cfg.get("interrupt_threshold", 10.0))):
		set_phase(Phase.RECOVER)
		interrupted.emit(self)
		Combat.events().interrupted.emit(self, packet.source)
	_on_hit(effective)


## Soin reçu d'un allié (Soigneur, GDD IA ennemie) : décidé par l'hôte seul, borné aux PV max ; la barre suit, l'invité
## reçoit la vie par l'instantané. Renvoie les PV réellement rendus (0 si mort ou déjà plein).
func receive_heal(amount: float) -> float:
	if is_dead or amount <= 0.0:
		return 0.0
	var applied := minf(amount, maxf(max_health - health, 0.0))
	if applied <= 0.0:
		return 0.0
	health += applied
	healed_total += applied
	health_bar.call("set_ratio", health / max_health)
	return applied


## Vrai pendant la préparation d'une attaque (télégraphe visible).
func is_winding_up() -> bool:
	return not is_dead and ai_phase == Phase.WINDUP


## Interrompt la préparation sans condition de recul (Contre-temps de Demain-9, audit des héros 2026-12-05) : mêmes
## limites que l'interruption R7 (ni Élite, ni boss, ni préparation non interruptible). Renvoie vrai si interrompu.
func interrupt_windup(source: Object) -> bool:
	if not is_winding_up() or is_elite or not _uses_skeleton() or not bool(data.get("interruptible", true)):
		return false
	set_phase(Phase.RECOVER)
	interrupted.emit(self)
	Combat.events().interrupted.emit(self, source)
	return true


## Point d'ancrage des chiffres de dégâts (écouteur Feedback).
func damage_number_anchor() -> Vector3:
	return global_position + Vector3(0.0, 2.0 * _visual_scale + 0.4, 0.0)


## Butin d'XP à la mort (appelé par l'écouteur XP de Combat.events().killed).
func drop_xp() -> void:
	if get_parent() == null:
		return
	var gem := XpGemScript.new() as Node3D
	gem.set("value", xp_value)
	gem.position = Vector3(global_position.x, 0.6, global_position.z)
	get_parent().add_child(gem)


## Flash d'un coup reçu (feedback local, ADR-0005 ; courbe AAA du 2026-12-03). `crit` : plus fort et plus long.
## Modèle 3D : pic blanc franc sur tout le corps (hold_ms) puis déclin expo (decay_ms) vers la couleur d'attaque
## éclaircie (code couleur du 2026-11-23), le tout porté par la passe `rim_flash` partagée de l'ennemi.
## Formes simples (et boss, sans passe) : fondu d'albédo de l'ancien flash.
## Mode photosensibilité : pas de pic blanc ; au-delà de 3 flashs/s, liseré faible (FlashGate.resolve).
func _flash(crit := false) -> void:
	var fb: Dictionary = GameData.get_domain("feedback")
	var flash: Dictionary = fb.get("flash", {})
	var grant := FlashGate.resolve(Feedback.flash_strength(false), bool(Feedback.get("photosensitive")), flash)
	var mix := float(grant["mix"])
	if mix <= 0.0:
		return
	var rim := _rim_cfg()
	var hit := hit_flash_color(_telegraph_color(), Color(str(rim.get("hit_color", "#FFF3DD"))), float(rim.get("hit_tint", 1.0)))
	if _model_mats.is_empty() or _rim == null:
		# Formes simples visibles : le corps lui-même clignote (inutile dès qu'un modèle 3D les cache)
		if bool(grant["rim_only"]):
			return
		_mat.albedo_color = _base_color.lerp(hit, mix * 0.5)
		create_tween().tween_property(_mat, "albedo_color", _base_color, Feedback.enemy_flash_time())
		return
	var s := HitFlashCurve.settings(flash, rim, crit, mix, bool(grant["peak"]), bool(grant["rim_only"]))
	_rim.call("hit", Color(str(flash.get("peak_color", "#FFFFFF"))), hit, float(s["strength"]), float(s["core"]),
			float(s["hold_s"]), float(s["decay_s"]), str(s["curve"]), float(s["emission"]))


## Écrasement léger du corps visuel d'un ennemi touché par un héros (2026-12-03, feedback.json > hit_common > squash) :
## Y−, XZ+ à volume constant, puis retour à l'échelle de repos. Seule `body.scale` change (le recul et la bascule de
## feedback_service.gd tiennent `position` et `rotation`) ; jamais le corps physique ni la collision. Pas sur les boss
## (visuels hors gabarit), ni pendant une préparation (le gonflement du télégraphe tient l'échelle), ni sur un mort.
func play_hit_squash(packet: RefCounted) -> void:
	var c: Dictionary = (GameData.get_domain("feedback").get("hit_common", {}) as Dictionary).get("squash", {})
	if c.is_empty() or is_dead or body == null or is_in_group("boss") or ai_phase == Phase.WINDUP:
		return
	if enemy_id in (c.get("rigid", []) as Array):
		return   # métal rigide (Tireur, 2026-12-10) : pas d'écrasement, le recul et la bascule suffisent
	if bool(packet.soft) or str(packet.team) != "hero" or int(packet.final_damage) <= 0:
		return
	var heavy := bool(packet.is_crit) or bool(packet.empowered) \
		or str(packet.tag) in ((GameData.get_domain("feedback").get("impact", {}) as Dictionary).get("heavy_tags", []) as Array)
	var hit := HitSquash.amount(c, heavy)
	if hit <= 0.0:
		return
	# Relance (revue 2026-12-03) : pic = max(courant, nouveau), l'aller repart du facteur courant (pas de retour à 1,0)
	_squash_amount = HitSquash.peak(_squash_now, hit)
	var from := HitSquash.start_fraction(_squash_now, _squash_amount)
	if _squash_tween != null and _squash_tween.is_valid():
		_squash_tween.kill()
	_squash_tween = create_tween()
	_squash_tween.tween_method(_set_squash, from, 1.0, maxf(float(c.get("in_s", 0.03)) * (1.0 - from), 0.001)) \
		.set_ease(Tween.EASE_OUT)
	_squash_tween.tween_method(_set_squash, 1.0, 0.0, maxf(float(c.get("back_s", 0.12)), 0.001)) \
		.set_trans(Tween.TRANS_SINE).set_ease(Tween.EASE_OUT)


func _set_squash(f: float) -> void:
	if is_dead or ai_phase == Phase.WINDUP or not is_instance_valid(body):
		_squash_now = 0.0   # écrasement annulé : le gonflement du télégraphe ou la mort tiennent l'échelle
		return
	_squash_now = _squash_amount * f
	_apply_body_scale()


## Facteur du pop d'apparition (tween de _ready) ; sans effet sur un mort (l'animation de mort tient l'échelle).
func _set_pop(k: float) -> void:
	if is_dead or not is_instance_valid(body):
		return
	_pop_k = k
	_apply_body_scale()


## Seul point d'écriture de body.scale pour le pop et l'écrasement : repos × pop × écrasement (HitSquash.body_scale).
func _apply_body_scale() -> void:
	body.scale = HitSquash.body_scale(_visual_scale, _pop_k, 0.0 if ai_phase == Phase.WINDUP else _squash_now)


## Couleur d'un coup reçu : couleur d'attaque `attack` éclaircie de `tint` vers `light` (0 = couleur d'attaque pure,
## 1 = `light`, l'ancien flash blanc). Exemple : `hit_flash_color(Color("#E0331F"), Color("#FFF3DD"), 0.35)`.
static func hit_flash_color(attack: Color, light: Color, tint: float) -> Color:
	var c := attack.lerp(light, clampf(tint, 0.0, 1.0))
	c.a = 1.0
	return c


func _die(killed_by_hero := true) -> void:
	if is_dead:
		return
	is_dead = true
	died_by_hero = killed_by_hero
	if _squash_tween != null and _squash_tween.is_valid():
		_squash_tween.kill()
	if _pop_tween != null and _pop_tween.is_valid():
		_pop_tween.kill()
	# (revue 2026-12-03) : un corps tué en plein écrasement repart de son échelle sans écrasement ; l'animation de
	# mort ci-dessous part de là (un gonflement de télégraphe n'est pas touché : _squash_now y vaut déjà 0)
	if _squash_now > 0.0 and is_instance_valid(body):
		_squash_now = 0.0
		body.scale = HitSquash.body_scale(_visual_scale, _pop_k, 0.0)
	if _rim != null:
		_rim.call("clear")   # le corps survit à l'ennemi : pas de liseré figé sur le cadavre
	if _uses_skeleton():
		set_phase(Phase.DEAD)
	remove_from_group("enemy")
	collision_layer = 0
	collision_mask = 0
	health_bar.visible = false
	_on_death(killed_by_hero)
	died.emit(self)
	# Butin d'XP, son de mort, réactions des objets : écouteurs de Combat.events().killed (GDD Combat R11)
	# Réseau (plan multijoueur E13c) : l'explosion est une zone de l'hôte, répliquée chez l'invité comme toute zone
	if has_affix("instable") and Rng.is_authority():
		var a: Dictionary = (_all_data["elite"]["affixes"] as Dictionary).get("instable", {})
		var burst := HazardScript.new() as Node3D
		burst.set("radius", float(a.get("radius", 3.5)))
		burst.set("warn_time", float(a.get("delay", 0.8)))
		burst.set("burst_damage", float(a.get("damage", 25)) * wave_damage_scale)
		burst.set("burst_knockback", float(a.get("knockback", 8.0)))
		burst.set("damage_type", str(a.get("damage_type", "foudre")))
		burst.set("color", Color(0.35, 0.7, 1.0))
		burst.set("sound", "explosion")
		get_parent().add_child(burst)
		burst.global_position = Vector3(global_position.x, 0.05, global_position.z)
	var tween := create_tween()
	tween.tween_property(body, "scale", Vector3.ONE * 1.4 * _visual_scale, 0.08)
	tween.tween_property(body, "scale", Vector3.ONE * 0.01, 0.15)
	tween.tween_callback(queue_free)


## Réaction propre au type à sa mort (explosion du Pétard…)
func _on_death(_killed_by_hero: bool) -> void:
	pass


func elite_mod(key: String) -> float:
	return EliteRules.type_mod(data, key, is_elite)


func _separate(desired: Vector3) -> Vector3:
	if is_decision_tick() or not _sep_ready:
		var c := Separation.contacts(global_position, _neighbor_positions(), _sep_dist * _visual_scale, _sep_look)
		_sep_aways = PackedVector3Array(c["aways"])
		_sep_push = c["push"]
		_sep_ready = true
	if _sep_aways.is_empty():
		return desired
	return Separation.apply_packed(desired, _sep_aways, _sep_push, _sep_gain)


## Contournement des obstacles bas de l'arène (chantier arène du 2026-11-14) : quand l'ennemi bute contre un décor
## statique à flanc raide (socle, fût), la part du mouvement qui rentre dans l'obstacle devient une glissade le long
## de sa face, à vitesse conservée, pendant `skirt_memory_ticks` ticks après le dernier contact (sinon il repart
## droit sur la cible, recogne et oscille sur place). Le côté est choisi au premier contact (vers la cible, sinon
## d'après la position : déterministe) et gardé tant que l'ennemi longe la même face.
## Les pentes gravissables (estrades, terrasses) ne comptent pas : l'ennemi les monte.
func _skirt_obstacles(desired: Vector3) -> Vector3:
	var speed := Vector2(desired.x, desired.z).length()
	if speed < 0.01:
		return desired
	if is_on_wall():
		for i in get_slide_collision_count():
			var col := get_slide_collision(i)
			if not (col.get_collider() is StaticBody3D):
				continue
			var n := col.get_normal()
			if n.y > 0.5:
				continue
			n.y = 0.0
			if n.length_squared() < 0.01:
				continue
			n = n.normalized()
			if desired.x * n.x + desired.z * n.z >= 0.0:
				continue
			if not _is_low_obstacle(col.get_position(), n):
				continue
			var memory := int(ai_cfg.get("skirt_memory_ticks", 20))
			# nouvelle face, ou contact perdu depuis longtemps : on choisit un côté ; sinon on garde le même
			if _skirt_quiet > memory * 3 or n.dot(_skirt_normal) < 0.7:
				var along := -n.z * desired.x + n.x * desired.z
				if absf(along) > speed * 0.1:
					_skirt_side = signf(along)
				else:
					_skirt_side = 1.0 if posmod(int(floor(global_position.x * 3.0 + global_position.z * 7.0)), 2) == 0 else -1.0
			_skirt_normal = n
			_skirt_left = memory
			_skirt_quiet = 0
			break
	_skirt_quiet += 1
	if _skirt_left <= 0:
		return desired
	_skirt_left -= 1
	if desired.x * _skirt_normal.x + desired.z * _skirt_normal.z >= 0.0:
		_skirt_left = 0   # la cible n'est plus derrière l'obstacle
		return desired
	var slide := Vector3(-_skirt_normal.z, 0.0, _skirt_normal.x) * _skirt_side * speed
	return Vector3(slide.x, desired.y, slide.z)


## Vrai si l'obstacle touché en `at` (normale `n`) est bas : son sommet, juste derrière le point de contact, est à
## moins de `skirt_max_height` au-dessus des pieds de l'ennemi. Les grands murs ne sont pas longés (l'IA de chaque
## type garde son comportement face à un mur, ex. le Tireur qui se replace).
func _is_low_obstacle(at: Vector3, n: Vector3) -> bool:
	var limit := float(ai_cfg.get("skirt_max_height", 1.6))
	var probe := Vector3(at.x - n.x * 0.1, global_position.y + limit + 0.5, at.z - n.z * 0.1)
	var ray := PhysicsRayQueryParameters3D.create(probe, Vector3(probe.x, global_position.y - 0.2, probe.z), 1)
	ray.hit_from_inside = true   # un mur plus haut que la sonde est touché dès son départ : il compte comme haut
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if hit.is_empty():
		return false
	var top := (hit["position"] as Vector3).y - global_position.y
	return top > 0.2 and top < limit


func _neighbor_positions() -> PackedVector3Array:
	var frame := Engine.get_physics_frames()
	if frame != _grid_frame:
		_grid_frame = frame
		_grid.clear()
		for n in get_tree().get_nodes_in_group("enemy"):
			var e := n as Node3D
			if e == null or e.is_in_group(&"flying"):
				continue   # les volants passent au-dessus : séparation entre eux seulement (volant.gd)
			var p := e.global_position
			var k := Separation.cell_of(p, _sep_cell)
			# Tableaux non typés (passés par référence) : un PackedArray rangé dans un Array serait copié à la lecture
			if not _grid.has(k):
				_grid[k] = [[], []]
			var bucket: Array = _grid[k]
			(bucket[0] as Array).append(p)
			(bucket[1] as Array).append(e.get_instance_id())
	var out := PackedVector3Array()
	var me := get_instance_id()
	var c := Separation.cell_of(global_position, _sep_cell)
	for dx in range(-1, 2):
		for dz in range(-1, 2):
			var bucket: Array = _grid.get(Vector2i(c.x + dx, c.y + dz), [])
			if bucket.is_empty():
				continue
			var ps: Array = bucket[0]
			var ids: Array = bucket[1]
			for k in ps.size():
				if int(ids[k]) != me:
					out.append(ps[k])
	return out


func _check_out_of_arena(delta: float) -> void:
	if global_position.y < _out_y:
		_below_arena_time += delta
		if _below_arena_time >= _out_delay:
			_die(false)
	else:
		_below_arena_time = 0.0


func set_phase(p: int) -> bool:
	if p != Phase.STUNNED and p == ai_phase:
		return true
	if not EnemyPhases.can_transition(ai_phase, p):
		push_warning("%s : transition refusée %s → %s" % [enemy_id, EnemyPhases.name_of(ai_phase), EnemyPhases.name_of(p)])
		return false
	ai_phase = p
	phase_time = 0.0
	phase_start_tick = Engine.get_physics_frames()
	_on_phase_entered(p)
	ai_phase_changed.emit(p, phase_start_tick)
	return true


## Projection contre le décor (idée retenue du 2026-12-02, `enemies.json > ai > wall_slam`) : après le déplacement,
## si le recul `push` d'un coup de héros armé rentre dans un mur ou un obstacle du décor (StaticBody3D) à au moins
## `min_impact_speed` m/s, l'ennemi est étourdi `stun_s` s (Élite : `elite_stun_s`), son recul s'arrête et le choc est
## annoncé (son, poussière, secousse proche, `wall_slammed`). Pas de dégât bonus (GDD Combat, cas limites). Le recul
## retombé sous ce seuil désarme l'ennemi : seul le coup qui le projette compte.
func _check_wall_slam(push: Vector3) -> void:
	var min_speed := float(_slam_cfg.get("min_impact_speed", 3.0))
	if is_dead or not can_wall_stun():
		_slam_armed = false
		return
	if is_on_wall():
		var max_ny := float(_slam_cfg.get("max_normal_y", 0.5))
		for i in get_slide_collision_count():
			var col := get_slide_collision(i)
			if not (col.get_collider() is StaticBody3D):
				continue
			var speed := EnemyRulesScript.wall_impact_speed(push, col.get_normal(), max_ny)
			var duration := EnemyRulesScript.wall_slam_stun(_slam_cfg, speed, is_elite)
			if duration <= 0.0:
				continue
			_slam_armed = false
			_knockback = Vector3.ZERO
			stun(duration)
			_on_wall_slam(col.get_position(), col.get_normal(), speed)
			return
	if Vector2(_knockback.x, _knockback.z).length() < min_speed:
		_slam_armed = false


## Vrai si une projection contre le décor peut étourdir cet ennemi maintenant (le Pétard mèche allumée : non, son
## explosion reste le contre prévu par le GDD).
func can_wall_stun() -> bool:
	return _uses_skeleton()


## Choc de la projection (serveur) : son, poussière au point de contact, secousse si le héros local est proche.
func _on_wall_slam(at: Vector3, normal: Vector3, speed: float) -> void:
	var present: Dictionary = _wall_slam_present()
	Audio.play("wall_slam", at)
	WallSlamFx.impact(get_parent(), at, normal, speed, present, _obstacle_top(at, normal))
	Feedback.shake_near("wall_slam", at)
	Feedback.hitstop(int(present.get("hitstop_ms", 60)), [body])   # le corps se fige un instant au choc
	wall_slammed.emit(self, at, last_pusher)


## Hauteur du sommet de l'obstacle touché en `at` (normale `n`), ou NAN s'il est plus haut que 3 m (grand mur).
func _obstacle_top(at: Vector3, n: Vector3) -> float:
	var flat := Vector3(n.x, 0.0, n.z).normalized()
	var probe := Vector3(at.x - flat.x * 0.1, global_position.y + 3.0, at.z - flat.z * 0.1)
	var ray := PhysicsRayQueryParameters3D.create(probe, Vector3(probe.x, global_position.y - 0.2, probe.z), 1)
	ray.hit_from_inside = true
	var hit := get_world_3d().direct_space_state.intersect_ray(ray)
	if hit.is_empty() or (hit["position"] as Vector3).y >= probe.y - 0.01:
		return NAN
	return (hit["position"] as Vector3).y


## Réglages de présentation de la projection (feedback.json > wall_slam).
func _wall_slam_present() -> Dictionary:
	return GameData.get_domain("feedback").get("wall_slam", {})


func _update_stun_mark(p: int, _tick: int) -> void:
	if p == Phase.STUNNED and not is_dead:
		if _stun_mark == null or not is_instance_valid(_stun_mark):
			var present := _wall_slam_present()
			_stun_mark = WallSlamFx.stun_mark(self, health_bar.position.y - float(present.get("mark_below_bar_m", 0.5)), present)
	elif _stun_mark != null and is_instance_valid(_stun_mark):
		_stun_mark.queue_free()
		_stun_mark = null


func stun(duration: float) -> void:
	if is_dead or duration <= 0.0 or not _uses_skeleton():
		return
	var already := ai_phase == Phase.STUNNED
	if set_phase(Phase.STUNNED):
		_stun_left = maxf(_stun_left, duration) if already else duration


func is_decision_tick() -> bool:
	return EnemyPhases.is_decision_tick(ticks_alive, _decision_interval)


func _uses_skeleton() -> bool:
	return not is_in_group("boss")


func _on_phase_entered(p: int) -> void:
	if p != Phase.WINDUP and p != Phase.DEAD and _mat != null:
		set_glow(0.0)
		body.scale = Vector3.ONE * _visual_scale


func ai_clock() -> float:
	return float(ticks_alive) / float(Telegraph.TICKS_PER_SECOND)


func living_heroes() -> Array:
	_refresh_heroes_cache()
	return _heroes_cache


func _refresh_heroes_cache() -> void:
	var frame := Engine.get_physics_frames()
	var ctx := match_context.get_instance_id() if is_instance_valid(match_context) else get_parent().get_instance_id()
	if frame == _heroes_frame and ctx == _heroes_ctx:
		return
	_heroes_frame = frame
	_heroes_ctx = ctx
	var list: Array = []
	if is_instance_valid(match_context) and match_context.has_method("living_heroes"):
		list = match_context.call("living_heroes")
	else:
		for h in get_tree().get_nodes_in_group("player"):
			if h is Node3D and not bool(h.get("_dead")):
				list.append(h)
	_heroes_cache = list
	_slots_cache = PackedInt32Array()
	for i in list.size():
		var slot: Variant = (list[i] as Object).get("slot") if is_instance_valid(list[i]) else null
		_slots_cache.append(int(slot) if slot != null else i)


func _find_match_context() -> Node:
	var node := get_parent()
	while node != null:
		var server := node.get_node_or_null("MatchServer")
		if server != null:
			return server
		node = node.get_parent()
	return null


func _no_target(delta: float) -> Vector3:
	match ai_phase:
		Phase.WINDUP:
			set_phase(Phase.RECOVER)
			return Vector3.ZERO
		Phase.MOVE:
			pass
		Phase.RECOVER:
			if phase_time >= float(data.get("recover", 0.5)):
				set_phase(Phase.MOVE)
			return Vector3.ZERO
		_:
			# Active : on laisse le type finir son attaque (il ne vise plus personne)
			return _think(delta)
	var c: Array = ai_cfg.get("arena_center", [0.0, 0.0])
	var to := Vector3(float(c[0]), 0.0, float(c[1])) - Vector3(global_position.x, 0.0, global_position.z)
	if to.length() <= float(ai_cfg.get("home_stop_distance", 1.0)):
		return Vector3.ZERO
	face(to, delta)
	return to.normalized() * move_speed
