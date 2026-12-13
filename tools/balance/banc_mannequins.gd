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
## - « meute » (2026-12-08, point 23 de l'audit complet) : 8 vrais Faucheurs aux PV sans fin qui CONVERGENT sur le
##   héros (le héros ne subit aucun dégât, il reste sur place et vise le plus proche) : la mêlée réelle, où les zones
##   posées au sol (Sceau de Sévère) touchent tout le paquet ;
## - « nettoyage » (2026-12-08, audit des héros § Sévère) : une vraie vague aux PV réels (`CLEAR_WAVE`), qui converge ;
##   le bot avance vers le plus proche ; on chronomètre le temps pour tout tuer (pas de dégâts perdus sur un mannequin).
## La puissance en vague retenue (`wave_dps_l1`) est la moyenne de « groupe » et « meute » (décision de Juan David du
## 2026-12-04 : le banc doit voir des ennemis qui convergent) ; « vague » (étalée, figée) reste affichée.
## Chaque essai donne aussi la part des dégâts par source (étiquette du coup : combo, compétence, passif…).
##
## Tactiques du bot (2026-12-08, audit des héros 2026-12-05 § 6 : le banc ignorait coups chargés, sauts, rappel,
## Bélier) : « base » est le bot historique (comparable aux mesures du 2026-12-02) ; les autres jouent un geste du kit
## (`TACTICS`). Chaque tactique passe tous les essais ; la meilleure donne le plafond « expert » de chaque essai.
## Les mannequins sont des Faucheurs figés (ni mouvement, ni attaque), sans armure ni résistance et avec des PV sans
## fin ; celui de la « cible » a le gabarit de collision du Contremaître (capsule de 1,7 m de rayon), comme un vrai boss. Le bot frappe comme celui de `partie_mesuree.gd` (appuis brefs toutes les 9 images, compétence toutes les
## 61 images), sans ultime, comme la rotation du modèle. Il se place à sa portée de frappe, sans reculer : ce banc mesure
## le kit, pas le placement.
##
## Linux : <godot> --headless --path . --fixed-fps 60 --audio-driver Dummy -s res://tools/balance/banc_mannequins.gd \
##   -- <sortie.json> [héros,…] [secondes=20] [tactiques=base,charge,…] [trace]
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
## Essais par tactique, dans l'ordre du rapport.
const TRIALS: Array[String] = ["cible", "groupe", "vague", "meute", "nettoyage"]
## Meute : rayon de départ (m) des Faucheurs qui convergent.
const PACK_RADIUS := 6.0
## Nettoyage : composition de la vague (type -> nombre), PV réels (multiplicateur 1), anneau de départ (m), limite (s).
## Pas de Tireur : il fuit au contact et le bot ne sait pas le coincer (mesuré le 2026-12-08 : un Tireur seul promené
## 50 s dans un coin), ce qui chronométrerait la poursuite et non le kit.
const CLEAR_WAVE := {"faucheur": 10, "tank": 2}
const CLEAR_RING := [8.0, 12.0]
const CLEAR_LIMIT_S := 60.0
const ENEMY_SCENES := {
	"faucheur": "res://src/gameplay/enemies/enemy.tscn",
	"tank": "res://src/gameplay/enemies/tank.tscn",
}
## Tactiques jouables par héros. base : clic toutes les ATTACK_EVERY images, compétence toutes les SKILL_EVERY.
## charge : clic maintenu jusqu'à pleine charge puis relâché (Estoc, Poussée, Éventail, Élan), compétence comme base.
## rappel (Fantassin) : la lame est rappelée RECALL_AFTER images après le lancer et relancée dès qu'elle est prête.
## plongeon (Fantassin, Demain-9) : saut, clic en l'air (Estoc plongeant, Piqué), puis clic (finisher ouvert).
## belier (Brèche) : dash vers la cible avec un clic pendant le dash (onde à l'arrivée) dès que le dash est prêt.
## proche (Demain-9) : se tient à CLOSE_RATIO de sa portée (l'élan des coups éloigne la cible).
const TACTICS := {
	"fantassin": ["base", "charge", "rappel", "plongeon"],
	"breche": ["base", "charge", "belier"],
	"severe": ["base", "charge"],
	"demain_9": ["base", "charge", "proche", "plongeon"],
}
const RECALL_AFTER := 18
const JUMP_LOOP := 54
const JUMP_ATTACK_AT := 8
const JUMP_FOLLOW_AT := 36
const CLOSE_RATIO := 0.3
## Brèche : images de garde avant le 2e appui qui lance les remparts.
const GUARD_THROW_AFTER := 6
## Contournement d'un Tank (repère du héros : x = droite, y = arrière) pendant le « nettoyage ».
const FLANK_MOVE := Vector2(1.0, -0.2)
## Hauteur de visée du bot (m) : celle de `hero_controller.json > aim > origin_height`, pour viser le sol à la cible.
const AIM_HEIGHT := 1.2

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
## Tactiques demandées (vide = toutes celles du héros).
var _only_tactics: Array[String] = []
var _tactic := "base"
var _trial_name := ""
## Données de charge du héros (`combos.charge`) et état des gestes de la tactique.
var _charge := {}
var _charge_t := -1
var _blade_out_since := -1
var _kills := 0
var _guard_since := -1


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
		elif arg.begins_with("tactiques="):
			for t in arg.trim_prefix("tactiques=").split(","):
				_only_tactics.append(t)
		else:
			_heroes.clear()
			for h in arg.split(","):
				_heroes.append(h)
	Combat.events().connect("damage_taken", _on_damage)
	var results := {}
	for hero: String in _heroes:
		results[hero] = {"tactiques": {}}
		for tactic: String in TACTICS.get(hero, ["base"]):
			if not _only_tactics.is_empty() and not _only_tactics.has(tactic):
				continue
			_tactic = tactic
			var per := {}
			for trial: String in TRIALS:
				per[trial] = await _trial(hero, trial)
			results[hero]["tactiques"][tactic] = per
		var base: Dictionary = results[hero]["tactiques"].get("base", results[hero]["tactiques"].values()[0])
		for trial: String in TRIALS:
			results[hero][trial] = base[trial]
		results[hero]["expert"] = _best_of(results[hero]["tactiques"])
		results[hero]["modele"] = _model_dps(hero)
	_report(results)
	quit(0)


## Un essai : arène vide (vagues arrêtées), héros au niveau 1 sans objet, `_seconds` de frappe (« nettoyage » : jusqu'à
## la mort du dernier ennemi, au plus CLEAR_LIMIT_S).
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
	var live := trial == "meute" or trial == "nettoyage"
	# Ennemis vivants : le héros ne subit rien (même protection que le hub), il mesure ses coups, pas sa survie
	if live:
		_player.set("hub_mode", true)
	var hero_data: Dictionary = GameData.load_json("res://assets/data/heroes/%s.json" % hero)
	_charge = ((hero_data.get("combos", {}) as Dictionary).get("charge", {}) as Dictionary)
	_charge_t = -1
	_blade_out_since = -1
	_guard_since = -1
	_kills = 0
	_trial_name = trial
	var reach := float((hero_data.get("attack", {}) as Dictionary).get("range", 2.6))
	var ratio := CLOSE_RATIO if _tactic == "proche" else RANGE_RATIO
	var keep := maxf(reach * ratio, MIN_RANGE if _tactic != "proche" else 0.8)
	var fwd := Vector3(0.0, 0.0, -1.0)
	_keep = keep
	_dummy_radius = BOSS_RADIUS if trial == "cible" else 0.0
	var center := _player.global_position + fwd * (keep + (GROUP_RADIUS if trial == "groupe" else BOSS_RADIUS))
	_dummies.clear()
	var types: Array[String] = []
	if trial == "nettoyage":
		for t: String in CLEAR_WAVE:
			for i in int(CLEAR_WAVE[t]):
				types.append(t)
	else:
		for i in (1 if trial == "cible" else GROUP_SIZE):
			types.append("faucheur")
	var count := types.size()
	for i in count:
		var d := (load(ENEMY_SCENES[types[i]]) as PackedScene).instantiate() as Node3D
		if trial != "nettoyage":
			d.set("health_multiplier", DUMMY_HEALTH_MULT)
		current_scene.add_child(d)
		var at := center
		var angle := TAU * float(i) / float(count)
		if trial == "groupe":
			at += Vector3(cos(angle), 0.0, sin(angle)) * GROUP_RADIUS
		elif trial == "vague":
			var row := i / 4
			var col := float(i % 4) - 1.5 + 0.5 * float(row)
			at = _player.global_position + fwd * (keep + 0.5 + WAVE_ROW_GAP * float(row)) + Vector3(col * WAVE_SPACING, 0.0, 0.0)
		elif trial == "meute":
			at = _player.global_position + Vector3(cos(angle), 0.0, sin(angle)) * PACK_RADIUS
		elif trial == "nettoyage":
			var r := lerpf(float(CLEAR_RING[0]), float(CLEAR_RING[1]), float(i % 3) / 2.0)
			at = _player.global_position + Vector3(cos(angle), 0.0, sin(angle)) * r
		d.global_position = Vector3(at.x, _player.global_position.y, at.z)
		if trial != "nettoyage":
			# Mannequin neutre : ni armure ni résistance (le Faucheur craint le feu)
			var data := (d.get("data") as Dictionary).duplicate(true)
			data["resist"] = {}
			d.set("data", data)
		if not live:
			d.set_physics_process(false)
		if trial == "cible":
			var capsule := CapsuleShape3D.new()
			capsule.radius = BOSS_RADIUS
			capsule.height = BOSS_HEIGHT
			var shape_node := d.get_node("CollisionShape3D") as CollisionShape3D
			shape_node.shape = capsule
			shape_node.position.y = BOSS_HEIGHT * 0.5
		if trial == "nettoyage" and d.has_signal("died"):
			d.connect("died", func(_e: Node3D) -> void: _kills += 1)
		_dummies.append(d)
	if trial != "nettoyage":
		for i in roundi(WARMUP_S * 60.0):
			_drive(i)
			await physics_frame
	_dealt = 0.0
	_by_tag = {}
	var ticks := roundi((CLEAR_LIMIT_S if trial == "nettoyage" else _seconds) * 60.0)
	var used := ticks
	for i in ticks:
		_drive(i)
		await physics_frame
		# Pas de montée de niveau pendant l'essai : les gemmes d'XP disparaissent
		for g: Node in get_nodes_in_group("xp_gem"):
			g.queue_free()
		if paused:
			paused = false
		if trial == "nettoyage" and _alive_count() == 0:
			used = i + 1
			break
		if _verbose and i % 300 == 0 and not _dummies.is_empty():
			var d0 := _dummies[0]
			print("BANC-TRACE %s %s %s t=%ds dégâts=%.0f héros=%s dist=%.2f vivants=%d" % [hero, _tactic, trial, i / 60,
					_dealt, _player.global_position.snapped(Vector3.ONE * 0.01),
					_player.global_position.distance_to(d0.global_position) if is_instance_valid(d0) else -1.0, _alive_count()])
			for d in _dummies:
				if is_instance_valid(d) and not bool(d.get("is_dead")):
					print("BANC-TRACE   vivant %s %s pv=%.0f" % [d.get("enemy_id"), d.global_position.snapped(Vector3.ONE * 0.1), float(d.get("health"))])
	var secs := float(used) / 60.0
	var dps := _dealt / secs
	var shares := {}
	for tag: String in _by_tag:
		shares[tag if tag != "" else "combo"] = snappedf(float(_by_tag[tag]) / maxf(_dealt, 1.0), 0.01)
	var row := {"dps": snappedf(dps, 0.1), "dealt": roundf(_dealt), "seconds": snappedf(secs, 0.01), "dummies": count,
			"keep_range": snappedf(keep, 0.01), "sources": shares}
	if trial == "nettoyage":
		row["cleared"] = _alive_count() == 0
		row["kills"] = count - _alive_count()
		print("BANC %s %s %s : %s en %.1f s (%d/%d tués)" % [hero, _tactic, trial,
				"vague nettoyée" if row["cleared"] else "PAS nettoyée", secs, row["kills"], count])
	else:
		print("BANC %s %s %s : %.1f dégâts/s sur %.0f s, part par source %s" % [hero, _tactic, trial, dps, secs, shares])
	return row


func _alive_count() -> int:
	var n := 0
	for d in _dummies:
		if is_instance_valid(d) and not d.is_queued_for_deletion() and not bool(d.get("is_dead")):
			n += 1
	return n


## Pilote le héros selon la tactique en cours : cible la plus proche, distance de frappe, compétence dès que possible,
## jamais l'ultime. « meute » : sur place ; « nettoyage » : avance vers la cible sans jamais reculer.
func _drive(tick: int) -> void:
	if _player == null or not is_instance_valid(_player):
		return
	var target: Node3D = null
	var best := INF
	for d in _dummies:
		if is_instance_valid(d) and not d.is_queued_for_deletion():
			var dist := d.global_position.distance_to(_player.global_position)
			if dist < best:
				best = dist
				target = d
	var move := Vector2.ZERO
	var yaw := 0.0
	var buttons := 0
	var held := 0
	if target == null:
		_player.call("submit_frame", InputFrame.make(tick, move, yaw, buttons))
		return
	var to := target.global_position - _player.global_position
	yaw = atan2(-to.x, -to.z)
	# Distance depuis la surface de la cible : il avance s'il est trop loin, recule s'il est trop près (les coups du
	# combo font avancer le héros, qui finirait par traverser la cible)
	var gap := Vector2(to.x, to.z).length() - _dummy_radius
	if _trial_name != "meute":
		if gap > _keep + 0.3:
			move = Vector2(0, -1)
		elif gap < _keep - 0.4 and _trial_name != "nettoyage":
			move = Vector2(0, 1)
	# Tank : son bouclier avant retire l'essentiel des coups (enemies.json > tank) ; comme un joueur, le bot le contourne
	if _trial_name == "nettoyage" and str(target.get("enemy_id")) == "tank" and gap < _keep + 1.0:
		move = FLANK_MOVE.normalized()
	var skill_now := tick % SKILL_EVERY == 0
	match _tactic:
		"charge":
			# Clic tenu de hold_ticks + full_ticks, relâché, puis récupération du coup avant la charge suivante
			var hold := int(_charge.get("hold_ticks", 16)) + int(_charge.get("full_ticks", 54))
			var cycle := hold + int(_charge.get("recover_ticks", 10)) + int(_charge.get("strike_ticks", [8, 13])[1] if _charge.has("strike_ticks") else 6) + 6
			var phase := tick % cycle
			if phase == 0:
				buttons |= InputFrame.ATTACK
			if phase < hold:
				held |= InputFrame.ATTACK
		"rappel":
			if tick % ATTACK_EVERY == 0:
				buttons |= InputFrame.ATTACK
			var out := bool(_player.call("_has_boomerang_out"))
			if out and _blade_out_since < 0:
				_blade_out_since = tick
			elif not out:
				_blade_out_since = -1
			# Lame en vol depuis RECALL_AFTER images : rappel ; lame en main : lancer dès que prête
			skill_now = (out and tick - _blade_out_since == RECALL_AFTER) or (not out and tick % 3 == 0)
		"plongeon":
			var phase := tick % JUMP_LOOP
			if phase == 0:
				buttons |= InputFrame.JUMP
			elif phase == JUMP_ATTACK_AT or phase == JUMP_FOLLOW_AT:
				buttons |= InputFrame.ATTACK
		"belier":
			if tick % ATTACK_EVERY == 0:
				buttons |= InputFrame.ATTACK
			if float(_player.call("get_dash_cooldown_ratio")) <= 0.0 and gap < 6.0:
				buttons |= InputFrame.DASH
				move = Vector2(0, -1)
				_charge_t = tick
			elif _charge_t >= 0 and tick - _charge_t == 2:
				buttons |= InputFrame.ATTACK
		_:
			if tick % ATTACK_EVERY == 0:
				buttons |= InputFrame.ATTACK
	var frame: RefCounted = InputFrame.make(tick, move, yaw, buttons, held | buttons)
	# Brèche : depuis l'audit des héros (2026-12-05) la garde interdit le combo ; face à des cibles qui ne frappent pas,
	# un joueur relance aussitôt les remparts (2e appui) au lieu de rester 1,35 s en garde
	if bool(_player.call("is_guarding")):
		if _guard_since < 0:
			_guard_since = tick
		elif tick - _guard_since == GUARD_THROW_AFTER:
			skill_now = true
	else:
		_guard_since = -1
	if skill_now:
		buttons |= InputFrame.SKILL
		frame = InputFrame.make(tick, move, yaw, buttons, held | buttons)
		# Le Sceau de Sévère se pose sous le viseur : le bot vise le sol au pied de sa cible, comme un joueur
		if _player.get("hero_id") == "severe":
			frame.call("with_aim", yaw, -atan2(AIM_HEIGHT, maxf(Vector2(to.x, to.z).length(), 0.1)))
	_player.call("submit_frame", frame)


func _on_damage(packet: RefCounted, target: Object) -> void:
	if target in _dummies and str(packet.get("team")) != "enemy":
		var amount := float(packet.get("final_damage"))
		_dealt += amount
		var tag := str(packet.get("tag"))
		_by_tag[tag] = float(_by_tag.get(tag, 0.0)) + amount


## Plafond « expert » : pour chaque essai, la meilleure tactique (DPS le plus haut ; « nettoyage » : vague nettoyée le
## plus vite). Renvoie {essai: {"tactique": …, "dps" ou "seconds": …}}.
func _best_of(tactics: Dictionary) -> Dictionary:
	var out := {}
	for trial: String in TRIALS:
		var best_name := ""
		var best_row := {}
		for t: String in tactics:
			var row: Dictionary = tactics[t][trial]
			var better := false
			if best_row.is_empty():
				better = true
			elif trial == "nettoyage":
				better = (bool(row["cleared"]) and not bool(best_row["cleared"])) \
						or (bool(row["cleared"]) == bool(best_row["cleared"]) and float(row["seconds"]) < float(best_row["seconds"]))
			else:
				better = float(row["dps"]) > float(best_row["dps"])
			if better:
				best_name = t
				best_row = row
		out[trial] = {"tactique": best_name, "dps": best_row.get("dps", 0.0), "seconds": best_row.get("seconds", 0.0),
				"cleared": best_row.get("cleared", true)}
	return out


## DPS de rotation ESTIMÉ par le modèle (sans recalage sur la mesure), niveau 1 sans objet (même essai que la « cible »).
func _model_dps(hero: String) -> float:
	var b := BalanceModel.Build.new(hero)
	return snappedf(BalanceModel.raw_rotation_dps(hero, b.hero, b.block, b.specials), 0.1)


## Puissance en vague d'un jeu d'essais : moyenne de « groupe » et « meute ».
static func wave_dps(rows: Dictionary) -> float:
	return (float((rows["groupe"] as Dictionary)["dps"]) + float((rows["meute"] as Dictionary)["dps"])) * 0.5


func _report(results: Dictionary) -> void:
	var ref: Dictionary = results.get("fantassin", {})
	var lines: Array[String] = ["| Héros | Cible | Groupe | Vague étalée | Meute | Nettoyage (s) | Modèle (cible) | Boss / Fantassin | Vague / Fantassin | Nettoyage / Fantassin |",
			"|---|---|---|---|---|---|---|---|---|---|"]
	var expert_lines: Array[String] = ["| Héros | Cible (tactique) | Groupe | Meute | Nettoyage (s) | Boss / Fantassin | Vague / Fantassin |",
			"|---|---|---|---|---|---|---|"]
	for hero: String in results:
		var r: Dictionary = results[hero]
		var single := float((r["cible"] as Dictionary)["dps"])
		var wave := wave_dps(r)
		var clear := float((r["nettoyage"] as Dictionary)["seconds"])
		var model := float(r["modele"])
		var has_ref := not ref.is_empty()
		r["wave_dps"] = snappedf(wave, 0.1)
		r["cible_sur_modele"] = snappedf(single / maxf(model, 0.1), 0.01)
		r["boss_sur_fantassin"] = snappedf(single / maxf(float((ref["cible"] as Dictionary)["dps"]), 0.1), 0.01) if has_ref else null
		r["vague_sur_fantassin"] = snappedf(wave / maxf(wave_dps(ref), 0.1), 0.01) if has_ref else null
		r["nettoyage_sur_fantassin"] = snappedf(float((ref["nettoyage"] as Dictionary)["seconds"]) / maxf(clear, 0.1), 0.01) if has_ref else null
		lines.append("| %s | %.0f | %.0f | %.0f | %.0f | %.1f%s | %.0f | %s | %s | %s |" % [hero, single,
				float((r["groupe"] as Dictionary)["dps"]), float((r["vague"] as Dictionary)["dps"]),
				float((r["meute"] as Dictionary)["dps"]), clear, "" if bool((r["nettoyage"] as Dictionary)["cleared"]) else " (non)",
				model, str(r["boss_sur_fantassin"]), str(r["vague_sur_fantassin"]), str(r["nettoyage_sur_fantassin"])])
		var e: Dictionary = r["expert"]
		var e_wave := (float(e["groupe"]["dps"]) + float(e["meute"]["dps"])) * 0.5
		r["expert_wave_dps"] = snappedf(e_wave, 0.1)
		var rows_ref: Dictionary = ref.get("expert", {})
		var e_boss_ratio: Variant = snappedf(float(e["cible"]["dps"]) / maxf(float(rows_ref["cible"]["dps"]), 0.1), 0.01) if not rows_ref.is_empty() else null
		var e_wave_ratio: Variant = snappedf(e_wave / maxf((float(rows_ref["groupe"]["dps"]) + float(rows_ref["meute"]["dps"])) * 0.5, 0.1), 0.01) if not rows_ref.is_empty() else null
		expert_lines.append("| %s | %.0f (%s) | %.0f (%s) | %.0f (%s) | %.1f (%s) | %s | %s |" % [hero,
				float(e["cible"]["dps"]), e["cible"]["tactique"], float(e["groupe"]["dps"]), e["groupe"]["tactique"],
				float(e["meute"]["dps"]), e["meute"]["tactique"], float(e["nettoyage"]["seconds"]), e["nettoyage"]["tactique"],
				str(e_boss_ratio), str(e_wave_ratio)])
	for line in lines:
		print("BANC " + line)
	print("BANC expert (meilleure tactique par essai) :")
	for line in expert_lines:
		print("BANC " + line)
	var f := FileAccess.open(_out_path, FileAccess.WRITE)
	if f == null:
		push_error("BANC écriture impossible : " + _out_path)
		return
	f.store_string(JSON.stringify({"results": results, "seconds": _seconds, "data_version": GameData.data_version,
			"table": "\n".join(lines), "table_expert": "\n".join(expert_lines)}, "\t"))
	f.close()
