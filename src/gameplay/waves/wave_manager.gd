extends Node3D
## Directeur de partie (GDD Vagues & apparitions + Gestion de partie, version tranche verticale).
## Préparation → vagues (budget de points tiré au hasard à graine, vagues spéciales, Élites à affixe)
## → boss final → victoire. Réapparitions solo, défaite quand il n'y a plus de vie.
## Chaque apparition est annoncée par un cercle au sol. Réglages : assets/data/arena_waves.json.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")

signal wave_started(wave: int, total: int)
signal special_wave(label: String, sub: String)
signal wave_cleared(wave: int)
signal kills_changed(kills: int)
signal enemy_killed(enemy: Node3D)
signal boss_spawned(boss: Node3D)
signal hero_respawning(seconds: float, lives_left: int)
signal lives_changed(lives_left: int)
signal victory(time: float, kills: int)
signal defeat(wave: int, kills: int)

## Conservés pour la scène (non utilisés : les scènes viennent de SCENES)
@export var melee_scene: PackedScene
@export var ranged_scene: PackedScene
## 0 = graine aléatoire
@export var seed_override := 0

const SCENES := {
	"rouillard": preload("res://src/gameplay/enemies/enemy.tscn"),
	"cracheur": preload("res://src/gameplay/enemies/enemy_ranged.tscn"),
	"bastion": preload("res://src/gameplay/enemies/bastion.tscn"),
	"petard": preload("res://src/gameplay/enemies/petard.tscn"),
}
const BOSSES := {
	"contremaitre": "res://src/gameplay/bosses/contremaitre.tscn",
	"mere_crachat": "res://src/gameplay/bosses/mere_crachat.tscn",
	"grand_recycleur": "res://src/gameplay/bosses/grand_recycleur.tscn",
}

enum Phase { PREP, WAVE, BREAK, BOSS, OVER }

var cfg := {}
var enemy_cfg := {}
var phase := Phase.PREP
var current_wave := 0
var kills := 0
var elapsed := 0.0
var game_over := false
var lives_left := 2
var current_special := ""
var boss: Node3D

var _phase_time := 0.0
var _queue: Array = []
var _group_timer := 0.0
var _pending_spawns := 0
var _normal_streak := 0
var _last_special := false
var _respawn_left := -1.0
var _player: Node3D
var mode := "complete"
var mode_cfg := {}
var defeat_reason := ""
var _mid_index := 0
var _boss_is_final := false
var _final_started := false
var _used_mid_bosses: Array = []


func _ready() -> void:
	cfg = GameData.get_domain("arena_waves")
	enemy_cfg = GameData.get_domain("enemies")
	mode = str(MatchSettings.mode) if MatchSettings.mode != "" else str(cfg.get("default_mode", "complete"))
	mode_cfg = (cfg.get("modes", {}) as Dictionary).get(mode, {})
	var chosen_seed := seed_override if seed_override != 0 else int(MatchSettings.seed)
	Rng.begin_match(chosen_seed if chosen_seed != 0 else Rng.random_master_seed())
	if not (MatchSettings.resume as Dictionary).is_empty():
		call_deferred("_restore", MatchSettings.resume)
		MatchSettings.resume = {}
	lives_left = int(cfg.get("solo_respawns", 2))
	_player = get_tree().get_first_node_in_group("player") as Node3D
	if _player:
		_player.connect("died", _on_player_died)
	ProfileService.begin_match(Rng.master_seed(), "arena_solo_" + mode, str(_player.get("hero_id")) if _player else "")
	_enter(Phase.PREP)


func total_waves() -> int:
	return int(mode_cfg.get("final_wave", 8))


func _enter(p: Phase) -> void:
	phase = p
	_phase_time = 0.0


func _process(delta: float) -> void:
	if game_over:
		return
	elapsed += delta
	_phase_time += delta
	_process_respawn(delta)
	if _check_schedule():
		return
	match phase:
		Phase.PREP:
			if _phase_time >= float(cfg.get("prep_time", 5.0)):
				_start_next_wave()
		Phase.WAVE:
			_process_spawning(delta)
			var cleared := _queue.is_empty() and _pending_spawns == 0 and _alive_count() == 0
			if cleared or _phase_time >= float(cfg.get("wave_duration", 65.0)):
				_end_wave()
		Phase.BREAK:
			if _phase_time >= float(cfg.get("break_time", 6.0)):
				var after: Array = mode_cfg.get("mid_boss_after_waves", [])
				if _mid_index < after.size() and current_wave >= int(after[_mid_index]):
					# Boss de mi-parcours : après la vague prévue OU à l'heure prévue (le premier des deux)
					_start_mid_boss()
				elif current_wave >= total_waves():
					_start_final_boss()
				else:
					_start_next_wave()
		Phase.BOSS:
			pass


# --- Vagues --------------------------------------------------------------------

func _start_next_wave() -> void:
	current_wave += 1
	current_special = _pick_special(current_wave)
	_queue = compose_wave(current_wave, current_special, _hero_count())
	_group_timer = 0.0
	_enter(Phase.WAVE)
	Audio.play("wave_start")
	wave_started.emit(current_wave, total_waves())
	if current_special != "":
		var sp: Dictionary = cfg["specials"][current_special]
		special_wave.emit(str(sp.get("label", "")), str(sp.get("sub", "")))


func _end_wave() -> void:
	_queue.clear()
	wave_cleared.emit(current_wave)
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)  # fin de vague : toute l'XP vient à toi
	_enter(Phase.BREAK)


func budget(w: int) -> float:
	return float(cfg.get("budget_base", 12.0)) + float(cfg.get("budget_growth", 1.3)) * float(w - 1)


func coop_scale(n: int) -> float:
	return 1.0 + float(cfg.get("coop_scale_per_player", 0.6)) * float(maxi(n, 1) - 1)


## F4 — type de vague : 25 % à partir de la vague 4, jamais deux d'affilée, garantie après 5 normales.
func _pick_special(w: int) -> String:
	var rng := Rng.stream("waves")
	if w < int(cfg.get("special_from_wave", 4)) or _last_special:
		_last_special = false
		_normal_streak += 1
		return ""
	var forced := _normal_streak >= int(cfg.get("special_pity", 5))
	if not forced and not rng.chance(float(cfg.get("special_chance", 0.25))):
		_normal_streak += 1
		return ""
	var options: Array = []
	var specials: Dictionary = cfg.get("specials", {})
	for key: String in specials:
		var sp: Dictionary = specials[key]
		if sp.has("requires") and not _is_unlocked(str(sp["requires"]), w):
			continue
		if w < int(sp.get("min_wave", 0)):
			continue
		options.append(key)
	if options.is_empty():
		_normal_streak += 1
		return ""
	_last_special = true
	_normal_streak = 0
	return str(rng.pick(options))


func _is_unlocked(type_id: String, w: int) -> bool:
	return w >= int((cfg.get("type_unlock_wave", {}) as Dictionary).get(type_id, 1))


## F1 + F2 + F3 : renvoie la file d'apparition [{type, elite, affix}], tirée dans le flux « waves ».
func compose_wave(w: int, special: String, heroes: int) -> Array:
	var rng := Rng.stream("waves")
	var spawns := Rng.stream("spawns")
	var types_cfg: Dictionary = enemy_cfg.get("types", {})
	var sp: Dictionary = (cfg.get("specials", {}) as Dictionary).get(special, {})
	var total := budget(w) * float(sp.get("budget_mult", 1.0)) * coop_scale(heroes)
	var weights: Dictionary = (cfg.get("type_weights", {}) as Dictionary).duplicate()
	var shares: Dictionary = (cfg.get("type_max_share", {}) as Dictionary).duplicate()
	if sp.has("types"):
		weights = (sp["types"] as Dictionary).duplicate()
		shares = {}
	if sp.has("share"):
		for k: String in sp["share"]:
			shares[k] = 1.0  # la vague spéciale « veut » ce type : on le favorise
			weights[k] = float(weights.get(k, 1.0)) * 3.0
	var spent := {}
	var left := total
	var queue: Array = []
	var guard := 0
	while guard < 500:
		guard += 1
		var options: Array = []
		var opt_w: Array = []
		for t: String in weights:
			if not _is_unlocked(t, w) or not types_cfg.has(t):
				continue
			var cost := float((types_cfg[t] as Dictionary).get("cost", 1.0))
			if cost > left + 0.0001:
				continue
			if shares.has(t) and float(spent.get(t, 0.0)) + cost > float(shares[t]) * total + 0.0001:
				continue
			options.append(t)
			opt_w.append(weights[t])
		if options.is_empty():
			break
		var picked := str(rng.pick_weighted_values(options, opt_w))
		var c := float((types_cfg[picked] as Dictionary).get("cost", 1.0))
		left -= c
		spent[picked] = float(spent.get(picked, 0.0)) + c
		queue.append({"type": picked, "elite": false, "affix": ""})
	rng.shuffle(queue)
	# Élites (en plus du budget), dans les 40 derniers pourcents de la file
	var n_elite := 0
	if w >= int(cfg.get("elite_from_wave", 3)):
		var e := (float(cfg.get("elite_base", 0.45)) + float(cfg.get("elite_growth", 0.03)) * float(w - 1)) * coop_scale(heroes)
		n_elite = int(floor(e))
		if spawns.chance(e - floor(e)):
			n_elite += 1
	n_elite += int(sp.get("extra_elites", 0))
	var unlocked: Array = []
	for t: String in types_cfg:
		if _is_unlocked(t, w):
			unlocked.append(t)
	var affixes: Array = ((enemy_cfg.get("elite", {}) as Dictionary).get("affixes", {}) as Dictionary).keys()
	for i in n_elite:
		var entry := {"type": str(spawns.pick(unlocked)), "elite": true, "affix": str(spawns.pick(affixes))}
		if bool(sp.get("elites_first", false)):
			queue.insert(0, entry)
		else:
			var lo := int(ceil(queue.size() * 0.6))
			queue.insert(spawns.int_range(mini(lo, queue.size()), queue.size()), entry)
	return queue


## F5 — plafond d'ennemis vivants selon le temps de partie.
func max_alive() -> int:
	var t := elapsed / 60.0
	var ramp := clampf(t / float(cfg.get("max_alive_ramp_minutes", 20.0)), 0.0, 1.0)
	var start := float(cfg.get("max_alive_start", 6))
	var value := (start + (float(cfg.get("max_alive_end", 30)) - start) * ramp) * coop_scale(_hero_count())
	if current_special != "":
		value *= float((cfg["specials"][current_special] as Dictionary).get("alive_mult", 1.0))
	return mini(roundi(value), int(cfg.get("max_alive_cap", 60)))


func _process_spawning(delta: float) -> void:
	if _queue.is_empty() or not _any_hero_alive():
		return
	_group_timer -= delta
	if _group_timer > 0.0:
		return
	var room := max_alive() - _alive_count() - _pending_spawns
	if room <= 0:
		return
	_group_timer = float(cfg.get("group_interval", 0.7))
	var spawns := Rng.stream("spawns")
	var first: Dictionary = _queue[0]
	var size := 1 if bool(first["elite"]) else spawns.int_range(1, int(cfg.get("group_size_max", 4)))
	size = mini(size, room)
	var center := _pick_spawn_position()
	var placed := 0
	while placed < size and not _queue.is_empty():
		var entry: Dictionary = _queue[0]
		if placed > 0 and (bool(entry["elite"]) or str(entry["type"]) != str(first["type"])):
			break
		_queue.pop_front()
		var offset := Vector3.ZERO
		if placed > 0:
			var a := spawns.range_f(0.0, TAU)
			offset = Vector3(cos(a), 0.0, sin(a)) * spawns.range_f(1.0, 2.5)
		_spawn_with_marker(entry, _clamp_to_arena(center + offset))
		placed += 1


func _spawn_with_marker(entry: Dictionary, pos: Vector3) -> void:
	_pending_spawns += 1
	var marker := MeshInstance3D.new()
	var disc := CylinderMesh.new()
	disc.top_radius = 0.9
	disc.bottom_radius = 0.9
	disc.height = 0.04
	marker.mesh = disc
	var mat := StandardMaterial3D.new()
	mat.shading_mode = BaseMaterial3D.SHADING_MODE_UNSHADED
	mat.albedo_color = _marker_color(str(entry["type"]))
	mat.transparency = BaseMaterial3D.TRANSPARENCY_ALPHA
	marker.material_override = mat
	marker.cast_shadow = GeometryInstance3D.SHADOW_CASTING_SETTING_OFF
	add_child(marker)
	marker.position = pos + Vector3(0.0, 0.03, 0.0)
	marker.scale = Vector3(0.1, 1.0, 0.1)
	var size := 1.8 if bool(entry["elite"]) else 1.0
	var tween := marker.create_tween()
	tween.tween_property(marker, "scale", Vector3(size, 1.0, size), float(cfg.get("marker_time", 0.6)))
	tween.tween_callback(func() -> void:
		marker.queue_free()
		_pending_spawns -= 1
		_spawn_enemy(entry, pos))


func _marker_color(type_id: String) -> Color:
	match type_id:
		"cracheur": return Color(0.4, 1.0, 0.3, 0.6)
		"petard": return Color(1.0, 0.55, 0.1, 0.6)
	return Color(1.0, 0.2, 0.1, 0.6)


func _spawn_enemy(entry: Dictionary, pos: Vector3) -> void:
	if game_over:
		return
	var scene: PackedScene = SCENES.get(str(entry["type"]), SCENES["rouillard"])
	var enemy := scene.instantiate() as Node3D
	var growth := float(cfg.get("health_growth_per_wave", 0.12))
	enemy.set("health_multiplier", 1.0 + growth * float(maxi(current_wave, 1) - 1))
	enemy.set("is_elite", bool(entry["elite"]))
	enemy.set("affix", str(entry.get("affix", "")))
	enemy.position = pos + Vector3(0.0, 0.3, 0.0)
	add_child(enemy)
	enemy.connect("died", _on_enemy_died)


## F6 — anneau autour d'un héros, jamais à moins de 8 m d'un héros, dans l'arène, sur sol libre.
func _pick_spawn_position() -> Vector3:
	var spawns := Rng.stream("spawns")
	var heroes := _living_heroes()
	var anchor := Vector3.ZERO
	if not heroes.is_empty():
		anchor = (spawns.pick(heroes) as Node3D).global_position
	var space := get_world_3d().direct_space_state
	var best := Vector3.ZERO
	var best_d := -1.0
	var rmin := float(cfg.get("spawn_ring_min", 9.0))
	var rmax := float(cfg.get("spawn_ring_max", 22.0))
	var min_d := float(cfg.get("spawn_min_distance", 8.0))
	for attempt in 25:
		var angle := spawns.range_f(0.0, TAU)
		var radius := spawns.range_f(rmin, rmax)
		var pos := _clamp_to_arena(Vector3(anchor.x + cos(angle) * radius, 0.0, anchor.z + sin(angle) * radius))
		var nearest := INF
		for h: Node3D in heroes:
			nearest = minf(nearest, Vector2(pos.x - h.global_position.x, pos.z - h.global_position.z).length())
		var query := PhysicsPointQueryParameters3D.new()
		query.position = pos + Vector3(0.0, 1.0, 0.0)
		query.collision_mask = 1
		var free := space.intersect_point(query, 1).is_empty()
		if free and nearest >= min_d:
			return pos
		if free and nearest > best_d:
			best_d = nearest
			best = pos
	return best


func _clamp_to_arena(p: Vector3) -> Vector3:
	var h := float(cfg.get("arena_half_size", 27.0))
	return Vector3(clampf(p.x, -h, h), p.y, clampf(p.z, -h, h))


func _alive_count() -> int:
	return get_tree().get_nodes_in_group("enemy").size()


func _living_heroes() -> Array:
	return get_tree().get_nodes_in_group("player").filter(func(h: Node) -> bool: return not bool(h.get("_dead")))


func _any_hero_alive() -> bool:
	return not _living_heroes().is_empty()


func _hero_count() -> int:
	return maxi(get_tree().get_nodes_in_group("player").size(), 1)


# --- Boss final -------------------------------------------------------------------

## Calendrier (GDD Gestion de partie F1) : boss de mi-parcours à heure fixe, boss final au plus tard,
## plafond de durée. Renvoie true si la boucle doit s'arrêter pour cette image.
func _check_schedule() -> bool:
	var cap := float(mode_cfg.get("hard_cap", 0))
	if cap > 0.0 and elapsed >= cap:
		defeat_reason = "time"
		_lose()
		return true
	if phase == Phase.BOSS or phase == Phase.OVER or phase == Phase.PREP:
		return false
	var times: Array = mode_cfg.get("mid_boss_times", [])
	if _mid_index < times.size() and elapsed >= float(times[_mid_index]):
		_start_mid_boss()
		return true
	var deadline := float(mode_cfg.get("final_boss_deadline", 0))
	if deadline > 0.0 and elapsed >= deadline and not _final_started:
		_start_final_boss()
		return true
	return false


## Rage du boss après 30:00 : +10 % de dégâts par minute, plafond ×2 (Gestion de partie F7).
func rage_mult() -> float:
	var start := float(mode_cfg.get("enrage_start", 0))
	if start <= 0.0 or elapsed < start:
		return 1.0
	var per_min := float(mode_cfg.get("enrage_per_minute", 0.1))
	return minf(1.0 + per_min * (elapsed - start) / 60.0, float(mode_cfg.get("enrage_max", 2.0)))


func _start_mid_boss() -> void:
	var pool: Array = (mode_cfg.get("mid_boss_pool", ["contremaitre"]) as Array).duplicate()
	for used in _used_mid_bosses:
		pool.erase(used)
	if pool.is_empty():
		pool = (mode_cfg.get("mid_boss_pool", ["contremaitre"]) as Array).duplicate()
	var boss_id := str(Rng.stream("boss").pick(pool))
	_used_mid_bosses.append(boss_id)
	var healths: Array = mode_cfg.get("mid_boss_health", [])
	var dmgs: Array = mode_cfg.get("mid_boss_damage_mult", [])
	var base_hp := float((GameData.get_domain("bosses").get(boss_id, {}) as Dictionary).get("health", 1.0))
	var hp_mult := float(healths[_mid_index]) / base_hp if _mid_index < healths.size() else 1.0
	var dmg_mult := float(dmgs[_mid_index]) if _mid_index < dmgs.size() else 1.0
	_mid_index += 1
	_queue.clear()
	_boss_is_final = false
	_spawn_boss(boss_id, hp_mult, dmg_mult)


func _start_final_boss() -> void:
	_final_started = true
	_queue.clear()
	_boss_is_final = true
	var boss_id := str(mode_cfg.get("final_boss", ""))
	if boss_id == "random":
		# Tranche verticale : un des boss du biome, tiré au hasard à graine
		var pool: Array = GameData.get_domain("bosses").get("final_boss_pool", ["contremaitre"])
		boss_id = str(Rng.stream("boss").pick(pool.duplicate()))
	_spawn_boss(boss_id, 1.0, 1.0)


func _spawn_boss(boss_id: String, hp_mult: float, dmg_mult: float) -> void:
	if not BOSSES.has(boss_id) or not ResourceLoader.exists(BOSSES[boss_id]):
		if _boss_is_final:
			_win()
		return
	_enter(Phase.BOSS)
	var scene := load(BOSSES[boss_id]) as PackedScene
	boss = scene.instantiate() as Node3D
	boss.set("health_multiplier", hp_mult)
	boss.set("damage_scale", dmg_mult)
	var pos := _pick_spawn_position()
	boss.position = pos + Vector3(0.0, 0.3, 0.0)
	add_child(boss)
	boss.connect("died", _on_boss_died)
	boss_spawned.emit(boss)


func _on_boss_died(_b: Node3D) -> void:
	kills += 1
	kills_changed.emit(kills)
	if _boss_is_final:
		_win()
		return
	# Boss de mi-parcours : récompense épique, puis la partie reprend
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)
	var ui := get_parent().get_node_or_null("LevelUpUI")
	if ui and ui.has_method("open_boss_offer"):
		ui.call_deferred("open_boss_offer")
	_enter(Phase.BREAK)


# --- Morts, réapparitions, fin de partie ----------------------------------------------

func _on_enemy_died(enemy: Node3D) -> void:
	kills += 1
	kills_changed.emit(kills)
	enemy_killed.emit(enemy)


func _on_player_died() -> void:
	if game_over:
		return
	if lives_left <= 0:
		_lose()
		return
	lives_left -= 1
	lives_changed.emit(lives_left)
	_respawn_left = float(cfg.get("respawn_delay", 3.0))
	hero_respawning.emit(_respawn_left, lives_left)


func _process_respawn(delta: float) -> void:
	if _respawn_left < 0.0:
		return
	if get_tree().paused:
		return
	_respawn_left -= delta
	if _respawn_left <= 0.0:
		_respawn_left = -1.0
		if is_instance_valid(_player):
			_player.call("respawn", _safe_point(), float(cfg.get("respawn_invulnerability", 2.0)))


## Gestion de partie F6 : point à ≥ 10 m de tout ennemi ; sinon le plus éloigné.
func _safe_point() -> Vector3:
	var candidates: Array[Vector3] = []
	var h := float(cfg.get("arena_half_size", 27.0)) - 3.0
	for x in [-h, -h / 2.0, 0.0, h / 2.0, h]:
		for z in [-h, -h / 2.0, 0.0, h / 2.0, h]:
			candidates.append(Vector3(x, 0.1, z))
	var best := Vector3(0.0, 0.1, 0.0)
	var best_d := -1.0
	for c in candidates:
		var nearest := INF
		for e in get_tree().get_nodes_in_group("enemy"):
			nearest = minf(nearest, (e as Node3D).global_position.distance_to(c))
		if nearest >= 10.0 and best_d < 10.0:
			return c
		if nearest > best_d:
			best_d = nearest
			best = c
	return best


func _lose() -> void:
	game_over = true
	_enter(Phase.OVER)
	_record("lost")
	defeat.emit(current_wave, kills)


func _win() -> void:
	game_over = true
	_enter(Phase.OVER)
	_record("won")
	victory.emit(elapsed, kills)


func _record(result: String) -> void:
	var lvl := int(_player.get("level")) if _player else 0
	var hero := str(_player.get("hero_id")) if _player else ""
	ProfileService.record_match(result, elapsed, kills, lvl, Rng.master_seed(), hero)


## Abandon volontaire (menu pause) : compte comme une défaite (GDD Profil R9).
func abandon() -> void:
	if game_over:
		return
	game_over = true
	_enter(Phase.OVER)
	_record("abandoned")
	defeat.emit(current_wave, kills)


# --- Suspension (solo, entre deux vagues) — GDD Profil R10 – R12, F4 ----------------------------------

func can_suspend() -> bool:
	return not game_over and (phase == Phase.BREAK or phase == Phase.PREP) and _respawn_left < 0.0 \
		and get_tree().get_nodes_in_group("player").size() == 1


func suspend() -> bool:
	if not can_suspend():
		return false
	var lvl_ui := get_parent().get_node_or_null("LevelUpUI")
	var data := {
		"data_version": GameData.data_version, "content_hash": GameData.content_hash,
		"seed": Rng.master_seed(), "mode": mode, "hero": str(_player.get("hero_id")),
		"rng": Rng.snapshot(), "wave": current_wave, "elapsed": elapsed, "kills": kills,
		"lives": lives_left, "mid_index": _mid_index, "used_mid": _used_mid_bosses,
		"final_started": _final_started, "normal_streak": _normal_streak, "last_special": _last_special,
		"rerolls": int(lvl_ui.get("rerolls_left")) if lvl_ui else 3,
		"player": _player.call("save_state"),
		"saved_at": Time.get_datetime_string_from_system(true),
	}
	game_over = true
	return ProfileService.save_suspend(data)


func _restore(data: Dictionary) -> void:
	Rng.restore(data["rng"])
	current_wave = int(data.get("wave", 0))
	elapsed = float(data.get("elapsed", 0.0))
	kills = int(data.get("kills", 0))
	lives_left = int(data.get("lives", 2))
	_mid_index = int(data.get("mid_index", 0))
	_used_mid_bosses = (data.get("used_mid", []) as Array).duplicate()
	_final_started = bool(data.get("final_started", false))
	_normal_streak = int(data.get("normal_streak", 0))
	_last_special = bool(data.get("last_special", false))
	var lvl_ui := get_parent().get_node_or_null("LevelUpUI")
	if lvl_ui:
		lvl_ui.set("rerolls_left", int(data.get("rerolls", 3)))
	_player.call("load_state", data.get("player", {}))
	kills_changed.emit(kills)
	lives_changed.emit(lives_left)
	wave_started.emit(current_wave, total_waves())
	# La partie reprend sur une pause, puis la vague suivante (ou le boss prévu)
	_enter(Phase.BREAK)
