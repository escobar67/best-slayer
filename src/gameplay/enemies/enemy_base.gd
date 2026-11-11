extends CharacterBody3D
## Base commune à tous les ennemis (GDD IA ennemie) : vie, armure, recul, flash, barre de vie,
## Élites et affixes, ciblage, préparations télégraphiées, mort.
## Chaque type hérite de ce script et remplit _setup() et _think(). Valeurs : assets/data/enemies.json.
## Squelette commun (story ia-001) : phases Apparition → Déplacement → Préparation → Active → Récupération,
## Étourdi et Mort à tout moment (table : enemy_phases.gd). L'IA ne tourne que sur le serveur (ADR-0006).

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
const DamageNumberModel := preload("res://src/core/feedback/damage_number_model.gd")
const TargetSelector := preload("res://src/gameplay/enemies/target_selector.gd")
const EliteRules := preload("res://src/gameplay/enemies/elite_rules.gd")
const Separation := preload("res://src/gameplay/enemies/separation.gd")
const Phase := EnemyPhases.Phase

signal died(enemy: Node3D)
## Changement de phase du squelette commun, avec le tick de début (envoyé aux clients pour synchroniser les télégraphes).
## (Le GDD l'appelle `phase_changed` ; ce nom est déjà pris par les phases de PV des boss.)
signal ai_phase_changed(phase: int, tick: int)
## Préparation annulée par un coup puissant (R7) — lu par les effets d'objets.
signal interrupted(enemy: Node3D)

## Mesure du coût de l'IA (CA-14) : désactivée en jeu ; un test l'active pour sommer le temps passé dans l'IA
## (hors move_and_slide, qui relève de la physique).
static var profile_ai := false
static var profile_usec := 0
## Grille de voisinage partagée, reconstruite une fois par tick de physique (séparation R6)
static var _grid_frame := -1
static var _grid := {}
## Héros vivants (et leur emplacement) lus une fois par tick et par contexte de partie, partagés par tous les ennemis
static var _heroes_frame := -1
static var _heroes_ctx := 0
static var _heroes_cache: Array = []
static var _slots_cache: PackedInt32Array = PackedInt32Array()

## Identifiant dans enemies.json
@export var enemy_id := "rouillard"
@export var turn_speed := 10.0

## Réglés par le gestionnaire de vagues AVANT l'apparition
var health_multiplier := 1.0
var is_elite := false
var affix := ""

@onready var body: Node3D = $Body
@onready var mesh: MeshInstance3D = $Body/Mesh
@onready var health_bar: Node3D = $HealthBar3D

var gravity: float = ProjectSettings.get_setting("physics/3d/default_gravity")
var data := {}
var max_health := 30.0
var move_speed := 4.0
var damage := 15.0
## Type de dégâts des attaques de ce type (GDD : physique, faille, feu…)
var damage_type := "physique"
## Bloc de stats propre à cet ennemi (ADR-0008) : seul le serveur le modifie, par add_modifier.
var stat_block: RefCounted
## Points d'armure (lus dans le bloc)
var armor: float:
	get: return stat_block.get_stat(&"armor") if stat_block else 0.0
var xp_value := 1
## Palier de valeur des gemmes (1/2/3 selon le temps de partie), posé par le directeur de vagues avant l'entrée dans l'arbre
var xp_scale := 1.0
var health := 0.0
var is_dead := false
## Résistance au recul (0 = recul complet, 1 = aucun recul)
var knockback_resist: float:
	get: return stat_block.get_stat(&"knockback_resist") if stat_block else 0.0

var _visual_scale := 1.0
var _prep_mult := 1.0
var _knockback := Vector3.ZERO
var _mat: StandardMaterial3D
var _base_color := Color.WHITE
## Position au début du tick précédent (pour les capsules balayées : bond, charge)
var prev_pos := Vector3.ZERO
## Cible courante (héros), choisie par menace (F1) — nom historique conservé pour les boss
var _player: Node3D
## Contexte de partie (MatchServer) qui fournit living_heroes() ; injectable, sinon cherché parmi les ancêtres
var match_context: Node
## Héros qui a porté le coup fatal (crédit de la gemme et des effets d'objets)
var killer: Node3D
## Dernier héros qui a repoussé cet ennemi (recul > 0) et quand (ai_clock) — crédit de l'explosion du Pétard (F5)
var last_pusher: Node3D
var last_push_at := -INF
var _selector := TargetSelector.new()
var _all_data := {}
## Réglages communs de l'IA (enemies.json → "ai")
var ai_cfg := {}

## Phase courante du squelette commun, temps passé dedans, tick (moteur) de son début
var ai_phase: int = Phase.SPAWN
var phase_time := 0.0
var phase_start_tick := 0
## Ticks de simulation vécus depuis l'apparition (rythme de décision, déterministe)
var ticks_alive := 0
var _stun_left := 0.0
# Réglages lus à chaque tick, copiés de ai_cfg une fois à l'apparition (CA-14 : pas de recherche de dictionnaire par tick)
var _spawn_time := 0.3
var _decision_interval := 3
var _sep_dist := 1.2
var _sep_gain := 12.0
var _sep_look := 1.25
## Contacts de séparation recalculés aux ticks de décision et réappliqués entre deux (CA-14)
var _sep_aways := PackedVector3Array()
var _sep_push := Vector3.ZERO
var _sep_ready := false
var _sep_cell := 2.4
var _out_y := -5.0
var _out_delay := 1.0
var _below_arena_time := 0.0


func _ready() -> void:
	add_to_group("enemy")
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
	_out_delay = float(ai_cfg.get("out_of_arena_delay", 1.0))
	_selector.configure(ai_cfg.get("targeting", {}))
	if match_context == null:
		match_context = _find_match_context()
	max_health = float(data.get("health", 30.0))
	move_speed = float(data.get("speed", 4.0))
	damage = float(data.get("damage", 10.0))
	damage_type = str(data.get("damage_type", "physique"))
	xp_value = roundi(float(data.get("xp", 1)) * xp_scale)
	stat_block = StatCatalog.create_block({"max_health": max_health, "armor": float(data.get("armor", 0.0)),
			"knockback_resist": float(data.get("knockback_resist", 0.0))})
	# Matériau propre à cet ennemi, pour qu'il clignote seul
	_mat = (mesh.get_surface_override_material(0) as StandardMaterial3D).duplicate()
	mesh.set_surface_override_material(0, _mat)
	_base_color = _mat.albedo_color
	if is_elite:
		_make_elite()
	# Croissance par vague et Élite : un modificateur multiplicatif étiqueté, comme les autres
	stat_block.add_modifier(&"max_health", "mult", health_multiplier, "wave_growth")
	max_health = stat_block.get_stat(&"max_health")
	health = max_health
	_player = _find_target()
	_setup()
	phase_start_tick = Engine.get_physics_frames()
	if not _uses_skeleton():
		ai_phase = Phase.MOVE  # les boss ont leur propre machine (INTRO, CHOOSE…) : pas d'Apparition commune
	# Apparition : petit "pop"
	body.scale = Vector3.ONE * 0.1 * _visual_scale
	create_tween().tween_property(body, "scale", Vector3.ONE * _visual_scale, 0.3) \
		.set_trans(Tween.TRANS_BACK).set_ease(Tween.EASE_OUT)


func _make_elite() -> void:
	# F3 : valeurs calculées par la règle pure (PV via le modificateur de vague ci-dessous)
	var elite: Dictionary = _all_data.get("elite", {})
	var stats := EliteRules.elite_stats(data, elite, 1.0)
	_visual_scale = float(stats["scale"])
	health_multiplier *= float(elite.get("health_mult", 5.0))
	damage = float(stats["damage"])
	xp_value *= int(elite.get("xp_mult", 8))
	var extra_resist := float(stats["knockback_resist"]) - knockback_resist
	if extra_resist > 0.0:
		stat_block.add_modifier(&"knockback_resist", "flat", extra_resist, "elite")
	_base_color = _base_color.lerp(Color(0.75, 0.12, 0.1), 0.55)
	_mat.albedo_color = _base_color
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


## Multiplicateur propre au type quand il est Élite (enemies.json → types.<id>.elite_mods), 1 sinon.
func elite_mod(key: String) -> float:
	return EliteRules.type_mod(data, key, is_elite)


func _apply_affix() -> void:
	var affixes: Dictionary = (_all_data.get("elite", {}) as Dictionary).get("affixes", {})
	# Exactement un affixe (R8) : si les Vagues n'en ont pas donné, tirage dans le flux « spawns »
	affix = EliteRules.ensure_affix(is_elite, affix, affixes,
			Rng.stream("spawns") if Rng.get_state() == Rng.State.SEEDED and Rng.is_authority() else null)
	if affix == "":
		return
	var a: Dictionary = affixes[affix]
	match affix:
		"rapide":
			move_speed *= float(a.get("speed_mult", 1.35))
			_prep_mult = float(a.get("prep_mult", 0.85))
		"blinde":
			stat_block.add_modifier(&"armor", "flat", float(a.get("armor", 50)), "affix:blinde")
	var label := Label3D.new()
	label.text = str(a.get("label", affix)).to_upper()
	label.billboard = BaseMaterial3D.BILLBOARD_ENABLED
	label.no_depth_test = true
	label.pixel_size = 0.01
	label.font_size = 36
	label.outline_size = 10
	label.modulate = _affix_color()
	label.position = health_bar.position + Vector3(0.0, 0.35, 0.0)
	add_child(label)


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
		velocity.y -= gravity * 2.0 * delta
	phase_time += delta
	if is_decision_tick() or not has_target():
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
	velocity.x = desired.x + _knockback.x
	velocity.z = desired.z + _knockback.z
	if profile_ai:
		profile_usec += Time.get_ticks_usec() - t0
	var before := global_position
	move_and_slide()
	prev_pos = before
	ticks_alive += 1
	_check_out_of_arena(delta)


## R6 : pas de superposition entre ennemis (distance mini entre centres, ×taille pour un Élite).
func _separate(desired: Vector3) -> Vector3:
	if is_decision_tick() or not _sep_ready:
		var c := Separation.contacts(global_position, _neighbor_positions(), _sep_dist * _visual_scale, _sep_look)
		_sep_aways = PackedVector3Array(c["aways"])
		_sep_push = c["push"]
		_sep_ready = true
	if _sep_aways.is_empty():
		return desired
	return Separation.apply_packed(desired, _sep_aways, _sep_push, _sep_gain)


## Centres des ennemis voisins (cellules adjacentes de la grille partagée), soi exclu.
## La grille stocke, par cellule, les positions et les identifiants des ennemis au premier appel du tick.
func _neighbor_positions() -> PackedVector3Array:
	var frame := Engine.get_physics_frames()
	if frame != _grid_frame:
		_grid_frame = frame
		_grid.clear()
		for n in get_tree().get_nodes_in_group("enemy"):
			var e := n as Node3D
			if e == null:
				continue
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


## Tué sans gemme après `out_of_arena_delay` s sous la limite (GDD, Edge Cases).
func _check_out_of_arena(delta: float) -> void:
	if global_position.y < _out_y:
		_below_arena_time += delta
		if _below_arena_time >= _out_delay:
			_die(false)
	else:
		_below_arena_time = 0.0


# --- Squelette commun ----------------------------------------------------------

## Passe dans la phase `p` si la table le permet. Renvoie false (et ne change rien) sinon.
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


## Étourdit l'ennemi `duration` s (effet de Combat) : immobile, sans attaque, puis retour en Déplacement.
func stun(duration: float) -> void:
	if is_dead or duration <= 0.0 or not _uses_skeleton():
		return
	var already := ai_phase == Phase.STUNNED
	if set_phase(Phase.STUNNED):
		_stun_left = maxf(_stun_left, duration) if already else duration


## Vrai un tick sur `decision_interval` (R11 : décisions à 20 Hz, mouvement à 60 Hz).
func is_decision_tick() -> bool:
	return EnemyPhases.is_decision_tick(ticks_alive, _decision_interval)


## Les boss gardent leur propre machine à états (GDD Boss scriptés) : pas d'Apparition ni d'Étourdi communs.
func _uses_skeleton() -> bool:
	return not is_in_group("boss")


# --- À remplir par chaque type d'ennemi ---------------------------------------

func _setup() -> void:
	pass


## Renvoie la vitesse horizontale voulue pour cette frame
func _think(_delta: float) -> Vector3:
	return Vector3.ZERO


## Appelé à chaque entrée dans une phase. Par défaut, efface le télégraphe (lueur, gonflement) hors Préparation.
func _on_phase_entered(p: int) -> void:
	if p != Phase.WINDUP and p != Phase.DEAD and _mat != null:
		set_glow(0.0)
		body.scale = Vector3.ONE * _visual_scale


## Appelé quand un coup ne tue pas. effective_knockback = recul après résistance.
func _on_hit(_effective_knockback: float) -> void:
	pass


## Appelé quand une attaque du type touche ou se déclenche (pour l'affixe Incendiaire)
func on_attack_performed(at: Vector3) -> void:
	if affix != "incendiaire":
		return
	var a: Dictionary = (_all_data["elite"]["affixes"] as Dictionary).get("incendiaire", {})
	var pool := HazardScript.new() as Node3D
	pool.set("radius", float(a.get("pool_radius", 1.5)))
	pool.set("warn_time", float(a.get("pool_warn", 0.3)))
	pool.set("duration", float(a.get("pool_duration", 3.0)))
	pool.set("dps", float(a.get("pool_dps", 6.0)))
	pool.set("tick_interval", float(a.get("pool_tick", 0.5)))
	pool.set("damage_type", str(a.get("damage_type", "feu")))
	pool.set("color", Color(1.0, 0.5, 0.1))
	get_parent().add_child(pool)
	pool.global_position = Vector3(at.x, 0.05, at.z)


# --- Outils communs ------------------------------------------------------------

## Horloge de l'ennemi en secondes (ticks vécus) : sert au ciblage, déterministe.
func ai_clock() -> float:
	return float(ticks_alive) / float(Telegraph.TICKS_PER_SECOND)


## Héros ciblables : MatchContext.living_heroes() (ADR-0002) ; hors partie (scène de test, hub), le groupe « player ».
func living_heroes() -> Array:
	_refresh_heroes_cache()
	return _heroes_cache


## Lit les héros vivants une fois par tick (et par contexte) : 60 ennemis ne refont pas 60 fois la même liste.
func _refresh_heroes_cache() -> void:
	var frame := Engine.get_physics_frames()
	var ctx := match_context.get_instance_id() if is_instance_valid(match_context) else 0
	if frame == _heroes_frame and ctx == _heroes_ctx:
		return
	_heroes_frame = frame
	_heroes_ctx = ctx
	var list: Array = []
	if ctx != 0 and match_context.has_method("living_heroes"):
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


## Cible par menace (F1, R4) parmi les héros vivants ; null si aucun.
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
				"targetable": not bool(hero.get("_dead"))})
	var picked := _selector.pick(candidates, ai_clock())
	return by_key.get(picked) as Node3D if picked != -1 else null


func _find_match_context() -> Node:
	var node := get_parent()
	while node != null:
		var server := node.get_node_or_null("MatchServer")
		if server != null:
			return server
		node = node.get_parent()
	return null


## Aucun héros ciblable (R4) : retour vers le centre de l'arène, sans attaquer ; une préparation est abandonnée.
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


func player_offset() -> Vector3:
	if not is_instance_valid(_player) or bool(_player.get("_dead")):
		return Vector3.ZERO
	var to := _player.global_position - global_position
	to.y = 0.0
	return to


func has_target() -> bool:
	return is_instance_valid(_player) and not bool(_player.get("_dead"))


## Durée de préparation (F2) : variation à graine ±prep_jitter (flux enemy_ai), affixe Rapide, arrondie au tick,
## jamais sous min_telegraph.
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
	var o := {"source": self, "team": "enemy", "type": damage_type}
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


## Dégâts de zone sur tous les héros (et optionnellement les ennemis) dans un rayon, sans atténuation (F5).
## `credit` : héros à qui les dégâts infligés aux ennemis sont crédités (null = personne).
func blast(center: Vector3, radius: float, amount: float, hurt_enemies: bool, knockback := 8.0,
		credit: Node3D = null, type := "") -> void:
	var t := type if type != "" else damage_type
	var world := get_world_3d()
	for hero in HitQuery.disc(world, center, radius, HitQuery.LAYER_HERO, [self]):
		Combat.hit(hero, amount, center, knockback, enemy_opts({"area": true, "type": t}))
	if hurt_enemies:
		var src: Node = credit if is_instance_valid(credit) else self
		for enemy in HitQuery.disc(world, center, radius, HitQuery.LAYER_ENEMY, [self]):
			Combat.hit(enemy, amount, center, knockback,
					enemy_opts({"area": true, "friendly_fire": true, "type": t, "source": src, "tag": "blast"}))


func set_glow(amount: float) -> void:
	_mat.emission_energy_multiplier = amount


## Profil lu par Combat.apply (armure en points, résistances par type).
func combat_profile() -> Dictionary:
	return {"armor": armor, "resist": data.get("resist", {}), "invulnerable": is_invulnerable_now(),
			"dead": is_dead, "team": "enemy"}


## Peut être surchargé (boss en entrée de scène, ennemi intouchable…)
func is_invulnerable_now() -> bool:
	return false


## Multiplicateur appliqué au dégât brut avant armure (bouclier du Bastion, étourdissement des boss).
func incoming_multiplier(_packet: RefCounted) -> float:
	return 1.0


## Appelé par Combat.apply avec les dégâts finaux.
func on_damage(final: int, packet: RefCounted) -> void:
	_take_damage(float(final), packet)


func _take_damage(dmg: float, packet: RefCounted) -> void:
	if is_dead:
		return
	var src: Node = packet.source
	if is_instance_valid(src) and src.is_in_group("player"):
		_selector.record_hit(src.get_instance_id(), ai_clock())  # F1 : « celui qui frappe attire »
		killer = src as Node3D
		if packet.knockback > 0.0:
			last_pusher = src as Node3D
			last_push_at = ai_clock()
	health -= dmg
	Feedback.number(self, global_position + Vector3(0.0, 2.0 * _visual_scale + 0.4, 0.0), dmg, packet.type, packet.is_crit,
			DamageNumberModel.raw_damage(packet.base, packet.damage_stat, packet.is_crit, packet.crit_damage))
	health_bar.call("set_ratio", health / max_health)
	var origin: Vector3 = packet.origin
	var dir := global_position - origin
	dir.y = 0.0
	var effective: float = packet.knockback * (1.0 - knockback_resist)
	_knockback = dir.normalized() * effective
	_flash()
	if health <= 0.0:
		_die(true)
		return
	# R7 : un coup puissant annule la préparation (jamais un Élite, jamais une préparation non interruptible)
	if _uses_skeleton() and Telegraph.interrupts(ai_phase == Phase.WINDUP, packet.knockback, knockback_resist, is_elite,
			bool(data.get("interruptible", true)), float(ai_cfg.get("interrupt_threshold", 10.0))):
		set_phase(Phase.RECOVER)
		interrupted.emit(self)
	_on_hit(effective)


## Flash blanc de confirmation (Feedback R2) ; atténué/limité en mode photosensibilité (R8).
func _flash() -> void:
	var k: float = Feedback.flash_strength(false)
	if k <= 0.0:
		return
	_mat.albedo_color = _base_color.lerp(Color.WHITE, k)
	create_tween().tween_property(_mat, "albedo_color", _base_color, Feedback.enemy_flash_time())


func _die(killed_by_hero := true) -> void:
	if is_dead:
		return
	is_dead = true
	if _uses_skeleton():
		set_phase(Phase.DEAD)
	remove_from_group("enemy")
	collision_layer = 0
	collision_mask = 0
	health_bar.visible = false
	_on_death(killed_by_hero)
	Audio.play("enemy_die", global_position)
	died.emit(self)
	if killed_by_hero:
		var gem := XpGemScript.new() as Node3D
		gem.set("value", xp_value)
		gem.position = Vector3(global_position.x, 0.6, global_position.z)
		get_parent().add_child(gem)
		if is_instance_valid(killer) and killer.has_method("on_enemy_killed"):
			killer.call("on_enemy_killed", self)
	if affix == "instable":
		var a: Dictionary = (_all_data["elite"]["affixes"] as Dictionary).get("instable", {})
		var burst := HazardScript.new() as Node3D
		burst.set("radius", float(a.get("radius", 3.5)))
		burst.set("warn_time", float(a.get("delay", 0.8)))
		burst.set("burst_damage", float(a.get("damage", 25)))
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
