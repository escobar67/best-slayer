extends SceneTree
## Banc d'essai au mannequin (option A du rapport `production/qa/equilibrage-20-vagues-2026-12-02.md`, 2026-12-02) :
## mesure les dégâts par seconde RÉELS de chaque kit, dans le jeu, à niveau et objets égaux (niveau 1, aucun objet),
## sur des mannequins immobiles, et les compare au DPS de rotation que prévoit le modèle d'équilibrage
## (`tests/balance/balance_model.gd > raw_rotation_dps`, même niveau et mêmes objets). Ses résultats se reportent dans
## `heroes/<id>.json > balance > measured`, qui recale le modèle des tests.
##
## Trois essais par héros :
## - « cible » : un seul mannequin (le boss) ;
## - « groupe » : 8 mannequins serrés devant le héros (une meute au contact) ;
## - « vague » : 8 mannequins étalés sur deux rangs de 5,4 m de large (une vague qui arrive, plus favorable aux
##   héros à distance et aux zones). La puissance en vague retenue est la moyenne de « groupe » et « vague ».
## Chaque essai donne aussi la part des dégâts par source (étiquette du coup : combo, compétence, passif…).
## Les mannequins sont des Faucheurs figés (ni mouvement, ni attaque), sans armure ni résistance et avec des PV sans
## fin ; celui de la « cible » a le gabarit de collision du Contremaître (capsule de 1,7 m de rayon), comme un vrai boss. Le bot frappe comme celui de `partie_mesuree.gd` (appuis brefs toutes les 9 images, compétence toutes les
## 61 images), sans ultime, comme la rotation du modèle. Il se place à sa portée de frappe, sans reculer : ce banc mesure
## le kit, pas le placement.
##
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/banc_mannequins.gd \
##   -- <sortie.json> [héros,…] [secondes=20]
## Sortie : un JSON par héros et par essai (DPS mesuré, DPS du modèle, rapport au Fantassin) et un tableau dans la
## console. Observation seulement : rien n'est modifié.

const InputFrame := preload("res://src/gameplay/player/input_frame.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")
const GameData := preload("res://src/core/game_data.gd")
const BalanceModel := preload("res://tests/balance/balance_model.gd")
const ARENA := "res://src/levels/arena/arena.tscn"
const DUMMY := "res://src/gameplay/enemies/enemy.tscn"
const HEROES: Array[String] = ["fantassin", "breche", "severe", "demain_9"]
## Rythme du bot (identique à partie_mesuree.gd) : outil de mesure, le jeu ne lit jamais ces valeurs.
const ATTACK_EVERY := 9
const SKILL_EVERY := 61
## Distance de frappe = portée de l'attaque × ce rapport, au moins MIN_RANGE (m).
const RANGE_RATIO := 0.6
const MIN_RANGE := 1.4
## Mannequins : PV × ce multiplicateur (ils ne meurent jamais pendant l'essai).
const DUMMY_HEALTH_MULT := 100000.0
## Groupe : nombre de mannequins et rayon du cercle (m) autour du centre du groupe.
const GROUP_SIZE := 8
const GROUP_RADIUS := 1.6
## Vague étalée : écart latéral entre deux mannequins et écart entre les deux rangs (m).
const WAVE_SPACING := 1.8
const WAVE_ROW_GAP := 2.0
## Gabarit de la cible unique : capsule du Contremaître (src/gameplay/bosses/contremaitre.tscn), rayon et hauteur (m).
const BOSS_RADIUS := 1.7
const BOSS_HEIGHT := 5.2
## Mise en place avant la mesure (s).
const WARMUP_S := 1.0

var _seconds := 20.0
var _out_path := ""
var _heroes: Array[String] = []
var _dealt := 0.0
## Dégâts de l'essai en cours par étiquette de coup (« » = coup sans étiquette, en général le combo).
var _by_tag := {}
var _player: CharacterBody3D
var _dummies: Array[Node3D] = []
## Rayon de collision des mannequins de l'essai en cours et distance de frappe du héros (m, depuis leur surface).
var _dummy_radius := 0.0
var _keep := 1.6
## « trace » en argument : position et dégâts chaque seconde (diagnostic).
var _verbose := false


func _initialize() -> void:
	_run.call_deferred()


func _run() -> void:
	var args := OS.get_cmdline_user_args()
	if args.is_empty():
		push_error("usage : -- <sortie.json> [héros,…] [secondes=20]")
		quit(2)
		return
	_out_path = args[0]
	_heroes = HEROES.duplicate()
	for arg: String in args.slice(1):
		if arg == "trace":
			_verbose = true
		elif arg.begins_with("secondes="):
			_seconds = float(arg.trim_prefix("secondes="))
		else:
			_heroes.clear()
			for h in arg.split(","):
				_heroes.append(h)
	Combat.events().connect("damage_taken", _on_damage)
	var results := {}
	for hero: String in _heroes:
		results[hero] = {}
		for trial: String in ["cible", "groupe", "vague"]:
			results[hero][trial] = await _trial(hero, trial)
		results[hero]["modele"] = _model_dps(hero)
	_report(results)
	quit(0)


## Un essai : arène vide (vagues arrêtées), héros au niveau 1 sans objet, mannequins figés, `_seconds` de frappe.
func _trial(hero: String, trial: String) -> Dictionary:
	var settings := root.get_node("MatchSettings")
	settings.set("hero", hero)
	settings.set("seed", 1)
	settings.set("mode", "complete")
	settings.set("map", "cour")
	settings.set("intro", false)
	settings.set("mutators", "off")
	change_scene_to_file(ARENA)
	for i in 30:
		await process_frame
	var waves := current_scene.find_child("WaveManager", true, false)
	if waves != null:
		waves.set_physics_process(false)
		waves.set_process(false)
	for e: Node in get_nodes_in_group("enemy"):
		e.queue_free()
	_player = get_first_node_in_group("player") as CharacterBody3D
	var hero_data: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % hero)
	var reach := float((hero_data.get("attack", {}) as Dictionary).get("range", 2.6))
	var keep := maxf(reach * RANGE_RATIO, MIN_RANGE)
	var fwd := Vector3(0.0, 0.0, -1.0)
	_keep = keep
	_dummy_radius = BOSS_RADIUS if trial == "cible" else 0.0
	var center := _player.global_position + fwd * (keep + (GROUP_RADIUS if trial == "groupe" else BOSS_RADIUS))
	_dummies.clear()
	var count := 1 if trial == "cible" else GROUP_SIZE
	for i in count:
		var d := (load(DUMMY) as PackedScene).instantiate() as Node3D
		d.set("health_multiplier", DUMMY_HEALTH_MULT)
		current_scene.add_child(d)
		var at := center
		if trial == "groupe":
			var angle := TAU * float(i) / float(count)
			at += Vector3(cos(angle), 0.0, sin(angle)) * GROUP_RADIUS
		elif trial == "vague":
			var row := i / 4
			var col := float(i % 4) - 1.5 + 0.5 * float(row)
			at = _player.global_position + fwd * (keep + 0.5 + WAVE_ROW_GAP * float(row)) + Vector3(col * WAVE_SPACING, 0.0, 0.0)
		d.global_position = Vector3(at.x, _player.global_position.y, at.z)
		# Mannequin neutre : ni armure ni résistance (le Faucheur craint le feu), figé
		var data := (d.get("data") as Dictionary).duplicate(true)
		data["resist"] = {}
		d.set("data", data)
		d.set_physics_process(false)
		if trial == "cible":
			var capsule := CapsuleShape3D.new()
			capsule.radius = BOSS_RADIUS
			capsule.height = BOSS_HEIGHT
			var shape_node := d.get_node("CollisionShape3D") as CollisionShape3D
			shape_node.shape = capsule
			shape_node.position.y = BOSS_HEIGHT * 0.5
		_dummies.append(d)
	for i in roundi(WARMUP_S * 60.0):
		_drive(i)
		await physics_frame
	_dealt = 0.0
	_by_tag = {}
	var ticks := roundi(_seconds * 60.0)
	for i in ticks:
		_drive(i)
		await physics_frame
		if _verbose and i % 60 == 0 and not _dummies.is_empty():
			var d0 := _dummies[0]
			print("BANC-TRACE %s %s t=%ds dégâts=%.0f héros=%s cible=%s dist=%.2f" % [hero, trial, i / 60, _dealt,
					_player.global_position.snapped(Vector3.ONE * 0.01), d0.global_position.snapped(Vector3.ONE * 0.01),
					_player.global_position.distance_to(d0.global_position)])
	var dps := _dealt / _seconds
	print("BANC %s %s : %.1f dégâts/s sur %.0f s" % [hero, trial, dps, _seconds])
	var shares := {}
	for tag: String in _by_tag:
		shares[tag if tag != "" else "combo"] = snappedf(float(_by_tag[tag]) / maxf(_dealt, 1.0), 0.01)
	print("BANC %s %s : part par source %s" % [hero, trial, shares])
	return {"dps": snappedf(dps, 0.1), "dealt": roundf(_dealt), "seconds": _seconds, "dummies": count,
			"keep_range": snappedf(keep, 0.01), "sources": shares}


## Frappe en continu la cible la plus proche, à sa distance de frappe, compétence dès que possible, jamais l'ultime.
func _drive(tick: int) -> void:
	if _player == null or not is_instance_valid(_player):
		return
	var target: Node3D = null
	var best := INF
	for d in _dummies:
		if is_instance_valid(d):
			var dist := d.global_position.distance_to(_player.global_position)
			if dist < best:
				best = dist
				target = d
	var move := Vector2.ZERO
	var yaw := 0.0
	var buttons := 0
	if target != null:
		var to := target.global_position - _player.global_position
		yaw = atan2(-to.x, -to.z)
		# Distance depuis la surface du mannequin : il avance s'il est trop loin, recule s'il est trop près (les coups
		# du combo font avancer le héros, qui finirait par traverser la cible)
		var gap := Vector2(to.x, to.z).length() - _dummy_radius
		if gap > _keep + 0.3:
			move = Vector2(0, -1)
		elif gap < _keep - 0.4:
			move = Vector2(0, 1)
		if tick % ATTACK_EVERY == 0:
			buttons |= InputFrame.ATTACK
		if tick % SKILL_EVERY == 0:
			buttons |= InputFrame.SKILL
	_player.call("submit_frame", InputFrame.make(tick, move, yaw, buttons))


func _on_damage(packet: RefCounted, target: Object) -> void:
	if target in _dummies and str(packet.get("team")) != "enemy":
		var amount := float(packet.get("final_damage"))
		_dealt += amount
		var tag := str(packet.get("tag"))
		_by_tag[tag] = float(_by_tag.get(tag, 0.0)) + amount


## DPS de rotation ESTIMÉ par le modèle (sans recalage sur la mesure), niveau 1 sans objet (même essai que la « cible »).
func _model_dps(hero: String) -> float:
	var b := BalanceModel.Build.new(hero)
	return snappedf(BalanceModel.raw_rotation_dps(hero, b.hero, b.block, b.specials), 0.1)


func _report(results: Dictionary) -> void:
	var ref: Dictionary = results.get("fantassin", {})
	var lines: Array[String] = ["| Héros | Cible (DPS) | Groupe (DPS) | Vague (DPS) | Modèle (DPS cible) | Cible / modèle | Boss / Fantassin | Vague / Fantassin |",
			"|---|---|---|---|---|---|---|---|"]
	for hero: String in results:
		var r: Dictionary = results[hero]
		var single := float((r["cible"] as Dictionary)["dps"])
		var group := (float((r["groupe"] as Dictionary)["dps"]) + float((r["vague"] as Dictionary)["dps"])) * 0.5
		var spread := float((r["vague"] as Dictionary)["dps"])
		var model := float(r["modele"])
		var ref_single := float((ref.get("cible", {}) as Dictionary).get("dps", 0.0)) if not ref.is_empty() else 0.0
		var ref_group := (float((ref.get("groupe", {}) as Dictionary).get("dps", 0.0))
				+ float((ref.get("vague", {}) as Dictionary).get("dps", 0.0))) * 0.5 if not ref.is_empty() else 0.0
		r["cible_sur_modele"] = snappedf(single / maxf(model, 0.1), 0.01)
		r["boss_sur_fantassin"] = snappedf(single / maxf(ref_single, 0.1), 0.01) if ref_single > 0.0 else null
		r["vague_sur_fantassin"] = snappedf(group / maxf(ref_group, 0.1), 0.01) if ref_group > 0.0 else null
		lines.append("| %s | %.0f | %.0f | %.0f | %.0f | %.2f | %s | %s |" % [hero, single,
				float((r["groupe"] as Dictionary)["dps"]), spread, model, r["cible_sur_modele"],
				str(r["boss_sur_fantassin"]), str(r["vague_sur_fantassin"])])
	for line in lines:
		print("BANC " + line)
	var f := FileAccess.open(_out_path, FileAccess.WRITE)
	if f == null:
		push_error("BANC écriture impossible : " + _out_path)
		return
	f.store_string(JSON.stringify({"results": results, "seconds": _seconds, "data_version": GameData.data_version,
			"table": "\n".join(lines)}, "\t"))
	f.close()
