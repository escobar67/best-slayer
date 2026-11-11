extends Node3D
## Directeur de partie (GDD Vagues & apparitions + Gestion de partie, version tranche verticale).
## Préparation → vagues (budget de points tiré au hasard à graine, vagues spéciales, Élites à affixe)
## → boss final → victoire. Réapparitions solo, défaite quand il n'y a plus de vie.
## Chaque apparition est annoncée par un cercle au sol. Réglages : assets/data/arena_waves.json.

const Rng := preload("res://src/core/rng.gd")
const GameData := preload("res://src/core/game_data.gd")
const XpMath := preload("res://src/gameplay/progression/xp_math.gd")
const MatchServerScript := preload("res://src/gameplay/match/match_server.gd")
const WaveComposer := preload("res://src/gameplay/waves/wave_composer.gd")
const WaveSchedule := preload("res://src/gameplay/waves/wave_schedule.gd")
const SpawnPlacer := preload("res://src/gameplay/waves/spawn_placer.gd")
const BossRules := preload("res://src/gameplay/bosses/boss_rules.gd")

signal wave_started(wave: int, total: int)
signal special_wave(label: String, sub: String)
signal wave_cleared(wave: int)
## R8 : un cercle est posé à `pos` ; l'ennemi apparaîtra `marker_ticks` ticks plus tard au même endroit.
signal spawn_announced(entry: Dictionary, pos: Vector3)
signal enemy_spawned(enemy: Node3D)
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
## État de partie : propriété exclusive de MatchServer (ADR-0011). Ici, lecture seule.
var server: Node
var phase: int:
	get: return server.phase if server else Phase.PREP
var kills: int:
	get: return server.kills if server else 0
var elapsed: float:
	get: return server.clock() if server else 0.0
var game_over: bool:
	get: return server.is_over() if server else false
var lives_left: int:
	get: return server.respawns_left() if server else 0
var defeat_reason: String:
	get: return server.defeat_reason if server else ""
var current_wave := 0
var current_special := ""
var boss: Node3D

var _phase_time := 0.0
var _queue: Array = []
var _group_timer := 0.0
## Annonces en cours (R8) : [{entry, pos, ticks, marker}], décomptées en ticks de simulation (60 Hz)
var _announced: Array = []
## Ennemis vivants apparus pendant la vague en cours (R10 : seuls eux bloquent la fin de vague au nettoyage)
var _wave_alive := 0
## État du tirage F4 {normal_streak, last_special} (voir WaveSchedule.pick_special)
var _special_state := WaveSchedule.new_special_state()
## Vrai pour la première vague après un boss de mi-parcours (jamais spéciale, F4)
var _after_boss := false
## Héros d'ancrage à tour de rôle (F6) ; -1 = à tirer dans « spawns » au prochain groupe
var _anchor_cursor := -1
var _player: Node3D
var mode := "complete"
var mode_cfg := {}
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
	server = get_parent().get_node_or_null("MatchServer")
	if server == null:
		server = MatchServerScript.new()
		server.name = "MatchServer"
		get_parent().add_child.call_deferred(server)
		await get_tree().process_frame
	server.start(mode, cfg, chosen_seed)
	server.kills_changed.connect(func(k: int) -> void: kills_changed.emit(k))
	server.respawns_changed.connect(func(n: int) -> void: lives_changed.emit(n))
	server.hero_respawning.connect(func(s: float, n: int) -> void: hero_respawning.emit(s, n))
	server.match_ended.connect(_on_match_ended)
	_player = get_tree().get_first_node_in_group("player") as Node3D
	if not (MatchSettings.resume as Dictionary).is_empty():
		call_deferred("_restore", MatchSettings.resume)
		MatchSettings.resume = {}
	_enter(Phase.PREP)


func _on_match_ended(_outcome: int, result: String, _reason: String) -> void:
	if result == "won":
		victory.emit(elapsed, kills)
	else:
		defeat.emit(current_wave, kills)


func total_waves() -> int:
	return int(mode_cfg.get("final_wave", 8))


## Lecture seule pour le HUD (GDD HUD R1) : secondes restantes de la vague en cours, -1 hors vague.
func wave_time_left() -> float:
	if phase != Phase.WAVE:
		return -1.0
	return maxf(float(cfg.get("wave_duration", 65.0)) - _phase_time, 0.0)


func _enter(p: int) -> void:
	server.set_phase(p)
	_phase_time = 0.0


func _physics_process(delta: float) -> void:
	if server == null or game_over:
		return
	_phase_time += delta
	_tick_announced()
	if _check_schedule():
		return
	match phase:
		Phase.PREP:
			if _phase_time >= float(cfg.get("prep_time", 5.0)):
				_start_next_wave()
		Phase.WAVE:
			_process_spawning(delta)
			if _is_wave_cleared() or _phase_time >= float(cfg.get("wave_duration", 65.0)):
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
	_anchor_cursor = -1
	_queue = compose_wave(current_wave, current_special, _hero_count())
	_wave_alive = 0
	_group_timer = 0.0
	_enter(Phase.WAVE)
	Audio.play("wave_start")
	wave_started.emit(current_wave, total_waves())
	if current_special != "":
		var sp: Dictionary = cfg["specials"][current_special]
		special_wave.emit(str(sp.get("label", "")), str(sp.get("sub", "")))


## R10 : toute la file est apparue (rien en attente, rien d'annoncé) et aucun ennemi de CETTE vague ne vit.
func _is_wave_cleared() -> bool:
	return _queue.is_empty() and _announced.is_empty() and _wave_alive <= 0


## Fin de vague (nettoyage ou 65 s) : la file restante est annulée ; les ennemis présents restent (R6, R10).
func _end_wave() -> void:
	_queue.clear()
	wave_cleared.emit(current_wave)
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)  # fin de vague : toute l'XP vient à toi
	_enter(Phase.BREAK)


## F1 (délègue à WaveComposer).
func budget(w: int) -> float:
	return WaveComposer.budget(w, cfg)


## F7 (délègue à WaveComposer).
func coop_scale(n: int) -> float:
	return WaveComposer.coop_scale(n, cfg)


## F4 — type de vague (délègue à WaveSchedule ; flux « waves »).
func _pick_special(w: int) -> String:
	var picked := WaveSchedule.pick_special(w, _special_state, _after_boss, cfg, Rng.stream("waves"))
	_after_boss = false
	return picked


func _is_unlocked(type_id: String, w: int) -> bool:
	return WaveComposer.is_unlocked(type_id, w, cfg)


## F1 + F2 + F3 : file d'apparition [{type, elite, affix}] (composition dans « waves », Élites dans « spawns »).
func compose_wave(w: int, special: String, heroes: int) -> Array:
	return WaveComposer.compose(w, special, heroes, cfg, enemy_cfg, Rng.stream("waves"), Rng.stream("spawns"))


## F5 + F7 + R15 — plafond d'ennemis vivants selon le temps de partie (délègue à WaveSchedule).
func max_alive() -> int:
	var alive_mult := 1.0
	if current_special != "":
		alive_mult = float((cfg["specials"][current_special] as Dictionary).get("alive_mult", 1.0))
	return WaveSchedule.max_alive(elapsed / 60.0, _hero_count(), alive_mult, cfg)


func _process_spawning(delta: float) -> void:
	if _queue.is_empty() or not _any_hero_alive():
		return
	_group_timer -= delta
	if _group_timer > 0.0:
		return
	var room := WaveSchedule.spawn_room(max_alive(), _alive_count(), _announced.size())
	if room <= 0:
		return
	_group_timer = float(cfg.get("group_interval", 0.7))
	var spawns := Rng.stream("spawns")
	var first: Dictionary = _queue[0]
	var size := 1 if bool(first["elite"]) else spawns.int_range(1, int(cfg.get("group_size_max", 4)))
	size = mini(size, room)
	var center := _pick_spawn_position()
	var heroes := _hero_positions()
	var hazards := _hazard_positions()
	var placed := 0
	while placed < size and not _queue.is_empty():
		var entry: Dictionary = _queue[0]
		if placed > 0 and (bool(entry["elite"]) or str(entry["type"]) != str(first["type"])):
			break
		_queue.pop_front()
		var pos := center
		if placed > 0:  # R7 : membres du groupe à moins de 3 m les uns des autres
			pos = SpawnPlacer.group_member(center, heroes, hazards, cfg, spawns, _is_free)
		_spawn_with_marker(entry, pos)
		placed += 1


## R8 : pose le cercle et enregistre l'annonce ; l'apparition est décomptée en ticks (`_tick_announced`).
## Le cercle n'est que l'image : sa croissance (Tween) n'a aucun effet sur le moment de l'apparition.
func _spawn_with_marker(entry: Dictionary, pos: Vector3) -> void:
	var ticks := roundi(float(cfg.get("marker_time", 0.6)) * MatchServerScript.TICKS_PER_SECOND)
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
	var size := float(cfg.get("marker_elite_scale", 1.8)) if bool(entry["elite"]) else 1.0
	marker.create_tween().tween_property(marker, "scale", Vector3(size, 1.0, size), float(ticks) / MatchServerScript.TICKS_PER_SECOND)
	_announced.append({"entry": entry, "pos": pos, "ticks": ticks, "marker": marker})
	spawn_announced.emit(entry, pos)


## Un tick de simulation : chaque annonce arrivée à terme fait apparaître son ennemi.
func _tick_announced() -> void:
	var i := 0
	while i < _announced.size():
		var a: Dictionary = _announced[i]
		a["ticks"] = int(a["ticks"]) - 1
		if int(a["ticks"]) > 0:
			i += 1
			continue
		_announced.remove_at(i)
		if is_instance_valid(a["marker"]):
			(a["marker"] as Node).queue_free()
		_spawn_enemy(a["entry"], a["pos"])


## R11 : annule les annonces en cours (cercles retirés, aucun ennemi n'en sortira).
func _cancel_announced() -> void:
	for a: Dictionary in _announced:
		if is_instance_valid(a["marker"]):
			(a["marker"] as Node).queue_free()
	_announced.clear()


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
	enemy.set("health_multiplier", WaveComposer.health_multiplier(current_wave, cfg))  # R12
	# F7 : la valeur des gemmes est divisée par M(N) (l'XP par joueur ne gonfle pas en coop)
	enemy.set("xp_scale", WaveSchedule.xp_scale(XpMath.value_tier(elapsed / 60.0, GameData.get_domain("progression")),
			_hero_count(), cfg))
	enemy.set("is_elite", bool(entry["elite"]))
	enemy.set("affix", str(entry.get("affix", "")))
	enemy.position = pos + Vector3(0.0, 0.3, 0.0)
	enemy.set_meta("spawn_wave", current_wave)
	add_child(enemy)
	enemy.connect("died", _on_enemy_died)
	_wave_alive += 1
	enemy_spawned.emit(enemy)


## F6 — anneau autour d'un héros vivant choisi à tour de rôle (délègue à SpawnPlacer ; flux « spawns »).
func _pick_spawn_position() -> Vector3:
	var spawns := Rng.stream("spawns")
	var heroes := _living_heroes()
	var anchor := Vector3.ZERO
	if not heroes.is_empty():
		if _anchor_cursor < 0:
			_anchor_cursor = spawns.int_range(0, heroes.size() - 1)
		anchor = (heroes[SpawnPlacer.anchor_index(_anchor_cursor, heroes.size())] as Node3D).global_position
		_anchor_cursor += 1
	return SpawnPlacer.pick(anchor, _hero_positions(), _hazard_positions(), cfg, spawns, _is_free)


## Sol libre : aucun obstacle (couche 1) à `spawn_free_probe_height` au-dessus du point. La sonde est basse
## (0,5 m) pour qu'une marche ou un obstacle bas compte aussi : un ennemi n'apparaît jamais dans un collisionneur.
func _is_free(pos: Vector3) -> bool:
	if not is_inside_tree():
		return true
	var query := PhysicsPointQueryParameters3D.new()
	query.position = pos + Vector3(0.0, float(cfg.get("spawn_free_probe_height", 0.5)), 0.0)
	query.collision_mask = 1
	return get_world_3d().direct_space_state.intersect_point(query, 1).is_empty()


func _hero_positions() -> Array:
	var out: Array = []
	for h: Node3D in _living_heroes():
		out.append(h.global_position)
	return out


## Zones dangereuses (groupe « hazard », comme MatchServer.safe_point).
func _hazard_positions() -> Array:
	var out: Array = []
	for z in get_tree().get_nodes_in_group("hazard"):
		out.append((z as Node3D).global_position)
	return out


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
		server.lose("time")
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
	return server.enrage_mult()


func _start_mid_boss() -> void:
	# GDD Boss scriptés R1 : tirage sans répétition dans le flux « boss »
	var boss_id := BossRules.pick_mid_boss(mode_cfg.get("mid_boss_pool", ["contremaitre"]), _used_mid_bosses, Rng.stream("boss"))
	_used_mid_bosses.append(boss_id)
	var healths: Array = mode_cfg.get("mid_boss_health", [])
	var dmgs: Array = mode_cfg.get("mid_boss_damage_mult", [])
	var base_hp := float((GameData.get_domain("bosses").get(boss_id, {}) as Dictionary).get("health", 1.0))
	var hp_mult := float(healths[_mid_index]) / base_hp if _mid_index < healths.size() else 1.0
	var dmg_mult := float(dmgs[_mid_index]) if _mid_index < dmgs.size() else 1.0
	_mid_index += 1
	_queue.clear()
	_cancel_announced()  # R11 : plus aucune apparition jusqu'à la mort du boss
	_boss_is_final = false
	_spawn_boss(boss_id, hp_mult, dmg_mult, _mid_index)


func _start_final_boss() -> void:
	_final_started = true
	_queue.clear()
	_cancel_announced()
	_boss_is_final = true
	var boss_id := str(mode_cfg.get("final_boss", ""))
	if boss_id == "random":
		# Tranche verticale : un des boss du biome, tiré au hasard à graine
		var pool: Array = GameData.get_domain("bosses").get("final_boss_pool", ["contremaitre"])
		boss_id = str(Rng.stream("boss").pick(pool.duplicate()))
	_spawn_boss(boss_id, 1.0, 1.0)


func _spawn_boss(boss_id: String, hp_mult: float, dmg_mult: float, xp_scale := 1) -> void:
	if not BOSSES.has(boss_id) or not ResourceLoader.exists(BOSSES[boss_id]):
		if _boss_is_final:
			server.win()
		return
	_enter(Phase.BOSS)
	var scene := load(BOSSES[boss_id]) as PackedScene
	boss = scene.instantiate() as Node3D
	boss.set("xp_scale", xp_scale)
	boss.set("health_multiplier", hp_mult)
	boss.set("damage_scale", dmg_mult)
	var pos := _pick_spawn_position()
	boss.position = pos + Vector3(0.0, 0.3, 0.0)
	add_child(boss)
	boss.connect("died", _on_boss_died)
	boss_spawned.emit(boss)


func _on_boss_died(_b: Node3D) -> void:
	server.register_kill(_boss_is_final)
	if _boss_is_final:
		server.win()
		return
	# Boss de mi-parcours : récompense épique, puis la partie reprend
	_after_boss = true  # F4 : la vague qui suit un boss est toujours normale
	for gem in get_tree().get_nodes_in_group("xp_gem"):
		gem.set("magnetized", true)
	var ui := get_parent().get_node_or_null("LevelUpUI")
	if ui and ui.has_method("open_boss_offer"):
		ui.call_deferred("open_boss_offer")
	_enter(Phase.BREAK)


# --- Morts, réapparitions, fin de partie ----------------------------------------------

func _on_enemy_died(enemy: Node3D) -> void:
	if int(enemy.get_meta("spawn_wave", -1)) == current_wave:
		_wave_alive -= 1
	server.register_kill()
	enemy_killed.emit(enemy)


## Abandon volontaire (menu pause) : compte comme une défaite (GDD Profil R9).
func abandon() -> void:
	server.abandon()


# --- Suspension (solo, entre deux vagues) — GDD Profil R10 – R12, F4 ----------------------------------

func can_suspend() -> bool:
	return not game_over and (phase == Phase.BREAK or phase == Phase.PREP) and not server.respawn_pending() \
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
		"final_started": _final_started, "normal_streak": int(_special_state["normal_streak"]),
		"last_special": bool(_special_state["last_special"]), "after_boss": _after_boss,
		"rerolls": int(lvl_ui.get("rerolls_left")) if lvl_ui else 3,
		"player": _player.call("save_state"),
		"saved_at": Time.get_datetime_string_from_system(true),
	}
	server.freeze_for_suspend()
	return ProfileService.save_suspend(data)


func _restore(data: Dictionary) -> void:
	Rng.restore(data["rng"])
	current_wave = int(data.get("wave", 0))
	server.restore({"tick": int(float(data.get("elapsed", 0.0)) * MatchServerScript.TICKS_PER_SECOND),
			"kills": int(data.get("kills", 0)), "respawns_used": server.respawns_total() - int(data.get("lives", 2))})
	_mid_index = int(data.get("mid_index", 0))
	_used_mid_bosses = (data.get("used_mid", []) as Array).duplicate()
	_final_started = bool(data.get("final_started", false))
	_special_state = {"normal_streak": int(data.get("normal_streak", 0)),
			"last_special": bool(data.get("last_special", false))}
	_after_boss = bool(data.get("after_boss", false))
	var lvl_ui := get_parent().get_node_or_null("LevelUpUI")
	if lvl_ui:
		lvl_ui.set("rerolls_left", int(data.get("rerolls", 3)))
	_player.call("load_state", data.get("player", {}))
	wave_started.emit(current_wave, total_waves())
	# La partie reprend sur une pause, puis la vague suivante (ou le boss prévu)
	_enter(Phase.BREAK)
