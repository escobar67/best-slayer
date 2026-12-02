extends SceneTree
## Partie mesurée (mission « Partie de 20 vagues équilibrée par des mesures », 2026-12-02) : joue une vraie partie
## complète de l'Arène (20 vagues, 3 boss) avec un bot « joueur moyen », sans écran, en accéléré, et écrit ce qui
## s'est passé, vague par vague : horloge de partie, durée, éliminations, dégâts infligés et reçus, morts, niveau,
## DPS réel du héros, PV moyens des ennemis rencontrés. `tools/balance/rapport_parties.py` agrège plusieurs parties.
##
## Le bot n'est pas un humain : il ne lit aucun télégraphe, n'utilise ni la forge ni les autels, prend la carte de plus
## haute rareté de chaque offre. Il mesure le rythme et la menace du jeu pour un joueur qui frappe sans esquiver ; un
## joueur réel meurt moins et tue plus vite. Les morts ne terminent pas la mesure : la partie reçoit autant de vies que
## nécessaire, et la « défaite réelle » (3e mort en solo) est notée à son heure.
##
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/partie_mesuree.gd
##   -- <héros> <graine> <fichier de sortie .json> [carte=cour|radome] [jeu=moyen|habile]
## « moyen » frappe sans esquiver ; « habile » esquive d'un dash latéral chaque préparation d'attaque (télégraphe)
## d'un ennemi proche ou du boss, avec 0,2 s de réaction. Un joueur réel se situe entre les deux.
## Deux parties en parallèle : donner à chacune son dossier de profil (`XDG_DATA_HOME=<dossier>`), sinon le profil
## joueur est partagé (« profil en lecture seule »).

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
## Rang des raretés pour le choix des cartes (le bot prend la plus rare ; égalité : la première).
const RARITY_RANK := {"commun": 0, "rare": 1, "super_rare": 2, "epique": 3, "legendaire": 4, "unique": 5}
## Garde-fou : au-delà, la mesure s'arrête (secondes de jeu ; la partie a son propre plafond à 40:00).
const MAX_SECONDS := 2700.0
## Comportement du bot (outil de mesure, pas de l'équilibrage : le jeu ne lit jamais ces valeurs).
const KEEP_RANGE_RATIO := 0.6      # distance de combat = portée de l'attaque × ce rapport (corps à corps)
const KEEP_RANGE_RATIO_RANGED := 0.85  # héros à distance (portée ≥ 5 m) : il garde ses distances
const BURST_LOSS := 0.25           # plus de cette part des PV perdue en 1 s : il recule et fuit d'un dash
const RETREAT_TICKS := 45          # durée du recul (0,75 s)
const TOO_CLOSE := 3.5             # héros à distance : recule si un ennemi est plus près que ça
const REACTION_TICKS := 12         # « habile » : temps de réaction avant l'esquive (0,2 s)
const DODGE_RANGE := 5.0           # « habile » : préparation d'un ennemi à moins de cette distance = menace
const DODGE_RANGE_BOSS := 14.0     # « habile » : préparation du boss à moins de cette distance = menace
const ENEMY_WINDUP := 2            # EnemyPhases.Phase.WINDUP
## Mesure « au contact » d'un combat de boss : héros vivant à moins de cette distance du centre du boss (m).
const BOSS_CONTACT := 7.0

var _hero_id := "fantassin"
var _seed := 1
var _out_path := ""
var _map := "cour"
var _skill := "moyen"
## « habile » : id d'instance de l'ennemi en préparation → tick où elle a été vue ; -1 = déjà esquivée.
var _windups := {}
var _dodges := 0
var _dodge_side := 1.0
var _retreat_until := -1000
var _strafe_until := 0
var _last_pos := Vector3.ZERO
var _stuck_count := 0
## [tick, PV perdus] des coups reçus pendant la dernière seconde.
var _losses: Array = []
var _player: CharacterBody3D
var _waves: Node
var _server: Node
var _tick := 0
var _keep_range := 1.6
var _ranged := false

var _done := false
var _result := "en cours"
var _deaths: Array = []
var _rows: Array = []
var _row: Dictionary = {}
var _bosses: Array = []
var _boss_row: Dictionary = {}
var _real_defeat := {}
var _dealt_total := 0.0
var _taken_total := 0.0
var _taken_by_source := {}
var _offers := 0
var _offer_rarities := {}


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() < 3:
		push_error("usage : -- <héros> <graine> <sortie.json> [carte=cour|radome]")
		quit(2)
		return
	_hero_id = args[0]
	_seed = int(args[1])
	_out_path = args[2]
	for arg: String in args.slice(3):
		if arg.begins_with("carte="):
			_map = arg.trim_prefix("carte=")
		elif arg.begins_with("jeu="):
			_skill = arg.trim_prefix("jeu=")
	var hero_data: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % _hero_id)
	var reach := float((hero_data.get("attack", {}) as Dictionary).get("range", 2.6))
	# Brèche (Rempart) a une portée de 5,8 m mais se joue au contact : avant le 2026-12-02 le bot la jouait comme une
	# héroïne à distance qui recule dès qu'un ennemi approche (rapport equilibrage-roles-2026-12-02)
	_ranged = reach >= 5.0 and str(hero_data.get("role_id", "")) != "rempart"
	_keep_range = maxf(reach * (KEEP_RANGE_RATIO_RANGED if _ranged else KEEP_RANGE_RATIO), 1.2)
	var settings := root.get_node("MatchSettings")
	settings.set("hero", _hero_id)
	settings.set("seed", _seed)
	settings.set("mode", "complete")
	settings.set("map", _map)
	settings.set("intro", false)
	change_scene_to_file(ARENA)
	for i in 30:
		await process_frame
	_player = get_first_node_in_group("player") as CharacterBody3D
	_waves = current_scene.find_child("WaveManager", true, false)
	_server = current_scene.get_node_or_null("MatchServer")
	if _player == null or _waves == null or _server == null:
		push_error("MESURE arène incomplète (héros %s, vagues %s, serveur %s)" % [_player, _waves, _server])
		quit(3)
		return
	_extend_lives()
	_waves.connect("wave_started", _on_wave_started)
	_waves.connect("wave_cleared", _on_wave_cleared)
	_waves.connect("boss_spawned", _on_boss_spawned)
	_waves.connect("enemy_spawned", _on_enemy_spawned)
	_waves.connect("victory", func(_t: float, _k: int) -> void: _finish("victoire"))
	_waves.connect("defeat", func(_w: int, _k: int) -> void: _finish("défaite"))
	_player.connect("died", _on_died)
	var ev: RefCounted = Combat.events()
	ev.connect("damage_taken", _on_damage)
	print("MESURE début : %s, graine %d, carte %s, jeu %s, distance de combat %.1f m" % [_hero_id, _seed, _map, _skill,
			_keep_range])
	while not _done:
		_tick += 1
		_handle_pause()
		_drive()
		_sample_boss()
		if _tick % 3600 == 0:
			print("MESURE %s %ds : vague %s, ennemis %d, niveau %d, morts %d" % [_hero_id, _clock(),
					_waves.get("current_wave"), get_nodes_in_group("enemy").size(), int(_player.get("level")),
					_deaths.size()])
		if _tick % 600 == 0 and not _boss_row.is_empty() and is_instance_valid(_boss_row.get("node")):
			var b := _boss_row["node"] as Node3D
			print("MESURE boss %s %ds : PV %.0f / %.0f, distance au héros %.1f m, état %s, héros PV %.0f" % [
					_boss_row["id"], _clock(), float(b.get("health")), float(b.get("max_health")),
					b.global_position.distance_to(_player.global_position), b.get("state"), float(_player.get("health"))])
		if _clock() > MAX_SECONDS:
			_finish("plafond de mesure")
		await physics_frame
	_write()
	quit(0)


## Vies sans limite pour la mesure : la 3e mort (défaite réelle en solo) est notée, la partie continue.
func _extend_lives() -> void:
	var cfg: Dictionary = (_server.get("cfg") as Dictionary).duplicate(true)
	cfg["solo_respawns"] = 999
	_server.set("cfg", cfg)


func _clock() -> float:
	return float(_server.call("pace_clock"))


func _stats_snapshot() -> Dictionary:
	var out := {"level": int(_player.get("level")), "max_health": float(_player.get("max_health"))}
	for key: String in ["damage_mult", "attack_speed_mult", "skill_damage_mult", "skill_cooldown_mult", "crit_chance",
			"crit_damage", "armor", "damage_taken_mult"]:
		out[key] = snappedf(float(_player.call("stat", key)), 0.001)
	return out


func _on_wave_started(wave: int, _total: int) -> void:
	_close_row()
	_row = {"wave": wave, "start": snappedf(_clock(), 0.1), "kills_start": int(_waves.get("kills")),
			"dealt": 0.0, "taken": 0.0, "deaths": 0, "enemy_hp_sum": 0.0, "enemy_count": 0,
			"special": str(_waves.get("current_special"))}


func _on_wave_cleared(wave: int) -> void:
	if _row.get("wave", -1) == wave:
		_row["end"] = snappedf(_clock(), 0.1)
		_close_row()


func _close_row() -> void:
	if _row.is_empty():
		return
	if not _row.has("end"):
		_row["end"] = snappedf(_clock(), 0.1)
	_row["duration"] = snappedf(float(_row["end"]) - float(_row["start"]), 0.1)
	_row["kills"] = int(_waves.get("kills")) - int(_row["kills_start"])
	_row.erase("kills_start")
	_row["dps"] = snappedf(float(_row["dealt"]) / maxf(float(_row["duration"]), 1.0), 0.1)
	_row["enemy_hp_avg"] = snappedf(float(_row["enemy_hp_sum"]) / maxf(float(_row["enemy_count"]), 1.0), 0.1)
	_row.erase("enemy_hp_sum")
	_row["hero"] = _stats_snapshot()
	_row["dealt"] = roundf(float(_row["dealt"]))
	_row["taken"] = roundf(float(_row["taken"]))
	_rows.append(_row)
	_row = {}


func _on_enemy_spawned(enemy: Node3D) -> void:
	if _row.is_empty() or enemy.get("max_health") == null:
		return
	_row["enemy_hp_sum"] = float(_row["enemy_hp_sum"]) + float(enemy.get("max_health"))
	_row["enemy_count"] = int(_row["enemy_count"]) + 1


func _on_boss_spawned(boss: Node3D) -> void:
	_close_row()
	_close_boss()
	_boss_row = {"id": str(boss.get("boss_id") if boss.get("boss_id") != null else boss.name),
			"start": snappedf(_clock(), 0.1), "health": float(boss.get("max_health")), "dealt": 0.0, "taken": 0.0,
			"deaths": 0, "level": int(_player.get("level")), "node": boss, "contact_time": 0.0, "contact_dealt": 0.0,
			"alive_time": 0.0}


## Héros vivant, près du boss : la part du combat où il peut le frapper.
func _in_contact() -> bool:
	var b: Variant = _boss_row.get("node")
	if b == null or not is_instance_valid(b) or _player == null or bool(_player.get("_dead")):
		return false
	return (b as Node3D).global_position.distance_to(_player.global_position) < BOSS_CONTACT


## Fin d'un combat de boss : boss mort ou libéré (pas `tree_exiting` : l'entrée en scène le déplace dans l'arbre).
func _sample_boss() -> void:
	if _boss_row.is_empty():
		return
	var b: Variant = _boss_row.get("node")
	if b == null or not is_instance_valid(b) or bool((b as Node).get("is_dead")):
		_close_boss()
		return
	var dt := 1.0 / 60.0
	if _player != null and not bool(_player.get("_dead")):
		_boss_row["alive_time"] = float(_boss_row["alive_time"]) + dt
	if _in_contact():
		_boss_row["contact_time"] = float(_boss_row["contact_time"]) + dt


func _close_boss() -> void:
	if _boss_row.is_empty():
		return
	_boss_row["end"] = snappedf(_clock(), 0.1)
	_boss_row["duration"] = snappedf(float(_boss_row["end"]) - float(_boss_row["start"]), 0.1)
	_boss_row["dealt"] = roundf(float(_boss_row["dealt"]))
	_boss_row["taken"] = roundf(float(_boss_row["taken"]))
	_boss_row.erase("node")
	_boss_row["contact_dps"] = snappedf(float(_boss_row["contact_dealt"]) / maxf(float(_boss_row["contact_time"]), 1.0), 0.1)
	_boss_row["contact_share"] = snappedf(float(_boss_row["contact_time"]) / maxf(float(_boss_row["duration"]), 1.0), 0.01)
	_boss_row["alive_share"] = snappedf(float(_boss_row["alive_time"]) / maxf(float(_boss_row["duration"]), 1.0), 0.01)
	_bosses.append(_boss_row)
	_boss_row = {}


func _on_damage(packet: RefCounted, target: Object) -> void:
	var amount := float(packet.get("final_damage"))
	if target == _player:
		_taken_total += amount
		var src: Object = packet.get("source")
		var key := "?"
		if src != null and is_instance_valid(src):
			key = (src as Node).scene_file_path.get_file().get_basename() if src is Node else str(src)
			if key == "":
				key = str((src as Node).name) if src is Node else "?"
		else:
			key = "projectile ou zone (source disparue)"
		_taken_by_source[key] = float(_taken_by_source.get(key, 0.0)) + amount
		_losses.append([_tick, amount])
		if not _row.is_empty():
			_row["taken"] = float(_row["taken"]) + amount
		if not _boss_row.is_empty():
			_boss_row["taken"] = float(_boss_row["taken"]) + amount
		return
	if str(packet.get("team")) != "enemy":
		_dealt_total += amount
		if not _row.is_empty():
			_row["dealt"] = float(_row["dealt"]) + amount
		if not _boss_row.is_empty() and target == _boss_row.get("node"):
			_boss_row["dealt"] = float(_boss_row["dealt"]) + amount
			if _in_contact():
				_boss_row["contact_dealt"] = float(_boss_row["contact_dealt"]) + amount


func _on_died() -> void:
	var w := int(_waves.get("current_wave"))
	_deaths.append({"clock": snappedf(_clock(), 0.1), "wave": w, "boss": not _boss_row.is_empty(),
			"level": int(_player.get("level"))})
	if not _row.is_empty():
		_row["deaths"] = int(_row["deaths"]) + 1
	if not _boss_row.is_empty():
		_boss_row["deaths"] = int(_boss_row["deaths"]) + 1
	if _deaths.size() == 3:
		_real_defeat = {"clock": snappedf(_clock(), 0.1), "wave": w}


## Offres d'amélioration et pauses : le bot choisit aussitôt la carte la plus rare, puis la partie reprend.
func _handle_pause() -> void:
	var ui := current_scene.get_node_or_null("LevelUpUI")
	if ui != null and bool(ui.get("_open")):
		var choices: Array = ui.get("_choices")
		var best := 0
		var best_rank := -1
		for i in choices.size():
			var item: Variant = choices[i]
			var rarity := str((item as Dictionary).get("rarity", "")) if item is Dictionary else ""
			var rank := int(RARITY_RANK.get(rarity, 0))
			if rank > best_rank:
				best_rank = rank
				best = i
		if not choices.is_empty():
			var rarity_name := str((choices[best] as Dictionary).get("rarity", "?")) if choices[best] is Dictionary else "?"
			_offer_rarities[rarity_name] = int(_offer_rarities.get(rarity_name, 0)) + 1
			_offers += 1
		ui.set("_opened_ms", -100000)
		ui.call("_pick", best)
	if paused:
		_server.call("set_paused", false)
		paused = false


func _target() -> Node3D:
	if not _boss_row.is_empty() and is_instance_valid(_boss_row.get("node")) \
			and not bool((_boss_row["node"] as Node).get("is_dead")):
		return _boss_row["node"]
	var best: Node3D = null
	var best_d := INF
	for e: Node in get_nodes_in_group("enemy"):
		var n := e as Node3D
		if n == null or not is_instance_valid(n) or bool(n.get("is_dead")):
			continue
		var d := n.global_position.distance_squared_to(_player.global_position)
		if d < best_d:
			best_d = d
			best = n
	return best


func _nearest_distance() -> float:
	var best := INF
	for e: Node in get_nodes_in_group("enemy"):
		var n := e as Node3D
		if n != null and is_instance_valid(n) and not bool(n.get("is_dead")):
			best = minf(best, n.global_position.distance_to(_player.global_position))
	return best


## Joueur moyen : face à sa cible, à sa distance de combat, frappe en continu (appuis brefs, jamais de coup chargé),
## compétence et ultime dès que possible. S'il perd plus de 25 % de ses PV en une seconde, il recule 0,75 s et fuit d'un
## dash (il n'y a pas de régénération : reculer plus longtemps ne sert à rien). Bloqué contre un obstacle, il le longe.
func _drive() -> void:
	if _player == null or not is_instance_valid(_player):
		_player = get_first_node_in_group("player") as CharacterBody3D
		return
	var target := _target()
	var buttons := 0
	var move := Vector2.ZERO
	var yaw := 0.0
	var pivot := _player.get("pivot") as Node3D
	if pivot != null:
		yaw = pivot.rotation.y
	_watch_stuck()
	if target != null:
		var to := target.global_position - _player.global_position
		yaw = atan2(-to.x, -to.z)
		var flat := Vector2(to.x, to.z).length()
		if _recent_loss() > float(_player.get("max_health")) * BURST_LOSS and _tick > _retreat_until + 60:
			_retreat_until = _tick + RETREAT_TICKS
			buttons |= InputFrame.DASH
		if _tick < _retreat_until or (_ranged and _nearest_distance() < TOO_CLOSE):
			move = Vector2(0, 1)
		elif flat > _keep_range:
			move = Vector2(0, -1)
		if _tick < _strafe_until and move.y < 0.0:
			move = Vector2(_dodge_side, -0.2).normalized()
		if flat < _keep_range + 4.0 and _tick % 9 == 0:
			buttons |= InputFrame.ATTACK
		if _tick % 61 == 0:
			buttons |= InputFrame.SKILL
		if _tick % 67 == 0:
			buttons |= InputFrame.ULTIMATE
		if _skill == "habile" and _should_dodge():
			move = Vector2(_dodge_side, 0.0)
			_dodge_side = -_dodge_side
			buttons |= InputFrame.DASH
			_dodges += 1
	else:
		move = Vector2(0, -1) if _player.global_position.length() > 6.0 else Vector2.ZERO
		if _player.global_position.length() > 6.0:
			yaw = atan2(_player.global_position.x, _player.global_position.z)
	_player.call("submit_frame", InputFrame.make(_tick, move, yaw, buttons))


## PV perdus pendant la dernière seconde.
func _recent_loss() -> float:
	while not _losses.is_empty() and int((_losses[0] as Array)[0]) < _tick - 60:
		_losses.pop_front()
	var total := 0.0
	for entry: Array in _losses:
		total += float(entry[1])
	return total


## Toutes les secondes : s'il a voulu avancer sans bouger de plus de 0,5 m, il longe l'obstacle 0,7 s.
func _watch_stuck() -> void:
	if _tick % 60 != 0:
		return
	var pos := _player.global_position
	if _tick >= _strafe_until and pos.distance_to(_last_pos) < 0.5 and _target() != null \
			and _target().global_position.distance_to(pos) > _keep_range + 3.0:
		_strafe_until = _tick + 42
		_dodge_side = -_dodge_side
		_stuck_count += 1
	_last_pos = pos


## « Habile » : vrai quand une préparation d'attaque menaçante est vue depuis REACTION_TICKS et pas encore esquivée.
func _should_dodge() -> bool:
	var seen := {}
	var due := false
	for e: Node in get_nodes_in_group("enemy"):
		var n := e as Node3D
		if n == null or not is_instance_valid(n) or bool(n.get("is_dead")):
			continue
		var is_boss := n.is_in_group("boss")
		var winding := int(n.get("state")) == 2 if is_boss else int(n.get("ai_phase")) == ENEMY_WINDUP
		var reach := DODGE_RANGE_BOSS if is_boss else DODGE_RANGE
		if not winding or n.global_position.distance_to(_player.global_position) > reach:
			continue
		var id := n.get_instance_id()
		var first := int(_windups.get(id, _tick))
		seen[id] = first
		if first >= 0 and _tick - first >= REACTION_TICKS:
			due = true
	if due:
		for id: int in seen:
			seen[id] = -1
	_windups = seen
	return due


func _finish(result: String) -> void:
	if _done:
		return
	_result = result
	_close_row()
	_close_boss()
	_done = true


func _write() -> void:
	var report := {"hero": _hero_id, "seed": _seed, "map": _map, "result": _result,
			"clock": snappedf(_clock(), 0.1), "waves": _rows, "bosses": _bosses, "deaths": _deaths,
			"real_defeat": _real_defeat, "damage_dealt": roundf(_dealt_total), "damage_taken": roundf(_taken_total),
			"taken_by_source": _taken_by_source, "offers": _offers, "offer_rarities": _offer_rarities,
			"skill": _skill, "dodges": _dodges, "stuck": _stuck_count,
			"final": _stats_snapshot(), "data_version": GameData.data_version}
	var f := FileAccess.open(_out_path, FileAccess.WRITE)
	if f == null:
		push_error("MESURE écriture impossible : " + _out_path)
		return
	f.store_string(JSON.stringify(report, "\t"))
	f.close()
	print("MESURE fin : %s graine %d → %s à %.0f s, vague %d, morts %d, défaite réelle %s" % [_hero_id, _seed, _result,
			_clock(), int(_waves.get("current_wave")), _deaths.size(), _real_defeat])
