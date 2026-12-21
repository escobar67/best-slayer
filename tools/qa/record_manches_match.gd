extends SceneTree
## Enregistre une partie COMPLÈTE des Manches de la Faille (GDD multijoueur-pvp.md D7) jouée par 4 bots, le héros du
## poste compris (même pilote que les autres, par `BotDriver`). Sert à juger le mode en mouvement : rythme, durées,
## éliminations, Braise, Gardien, et ce qu'on voit à l'écran pendant toute la partie.
##
## Deux usages, toujours avec --fixed-fps 60 (temps de jeu exact quelle que soit la lenteur de la machine) :
##   mesures (sans image) : <godot> --headless --fixed-fps 60 --path . -s res://tools/qa/record_manches_match.gd -- mesures <dossier>
##   film (images)        : VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1280x720x24" <godot> \
##       --fixed-fps 60 --path . --rendering-driver vulkan --audio-driver Dummy --resolution 1280x720 \
##       -s res://tools/qa/record_manches_match.gd -- film <dossier> [images entre deux vues, défaut 120]
## En film, le rendu est coupé entre deux vues (RenderingServer.render_loop_enabled) : seules les vues coûtent.
## Fichiers : <dossier>/evenements.jsonl (une ligne par événement), echantillons.jsonl (état chaque seconde),
## bilan.json (par manche : durée, issue, premier contact, coups entre héros, morts), vues/<image>_<motif>.png.

const Director := preload("res://src/gameplay/pvp/manches_director.gd")
const BotDriver := preload("res://src/gameplay/player/bot_driver.gd")
const Combat := preload("res://src/gameplay/combat/combat.gd")

const FPS := 60.0
const MAX_FRAMES := 60 * 60 * 12   # 12 min de jeu au plus

var _arena: Node
var _director: Node
var _mode := "mesures"
var _out := ""
var _every := 120
var _frames := 0
var _events: FileAccess
var _samples: FileAccess
var _rounds: Array = []
var _cur := {}
var _shot_at := -1
var _shot_tag := ""
var _queue: Array = []
var _end_frame := -1
var _hooked := false
var _hp_hits := {}


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_mode = args[0] if args.size() > 0 else "mesures"
	_out = args[1] if args.size() > 1 else "/tmp/manches-partie"
	_every = int(args[2]) if args.size() > 2 else 120
	DirAccess.make_dir_recursive_absolute(_out.path_join("vues"))
	_events = FileAccess.open(_out.path_join("evenements.jsonl"), FileAccess.WRITE)
	_samples = FileAccess.open(_out.path_join("echantillons.jsonl"), FileAccess.WRITE)
	TranslationServer.set_locale("fr")
	var settings := root.get_node_or_null("Settings")
	if settings != null and settings.get("gameplay") is Dictionary:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	(load("res://src/core/game_data.gd") as GDScript).call("reload_if_loaded")
	if _mode == "film":
		_render(false)
	_arena = (load("res://src/levels/pvp/manches_arena.tscn") as PackedScene).instantiate()
	root.add_child(_arena)


func _t() -> float:
	return snappedf(float(_frames) / FPS, 0.01)


func _log(kind: String, data := {}) -> void:
	var line := {"t": _t(), "manche": int(_director.get("round_index")) if _director != null else 0, "evt": kind}
	line.merge(data)
	_events.store_line(JSON.stringify(line))
	print("[", _t(), "] ", kind, " ", data)


func _name(n: Variant) -> String:
	if not (n is Object) or not is_instance_valid(n):
		return ""
	var hid: Variant = (n as Object).get("hero_id")
	if hid != null:
		return "%s(%s)" % [str(hid), Director.team_of(n)]
	return str((n as Node).name)


func _hook() -> void:
	_hooked = true
	var d := _director
	d.connect("phase_changed", func(p: int, r: int) -> void:
		_log("phase", {"phase": Director.Phase.keys()[p], "round": r})
		if p == Director.Phase.FIGHT:
			_cur = {"index": r, "start": _t(), "first_contact": -1.0, "hero_hits": 0, "hero_damage": 0.0, "deaths": [],
				"monster_hits": 0, "braise_lit": -1.0, "gardien_out": -1.0, "gardien_slain": "", "revives": 0,
				"overtime": false, "closing": -1.0}
		_want("phase_%s" % str(Director.Phase.keys()[p]).to_lower(), 20 if p != Director.Phase.SHOP else 70))
	d.connect("round_decided", func(w: String, reason: String, score: Dictionary) -> void:
		_log("manche_finie", {"gagnant": w, "raison": reason, "score": score.duplicate()})
		if not _cur.is_empty():
			_cur["duration"] = snappedf(_t() - float(_cur["start"]), 0.01)
			_cur["winner"] = w
			_cur["reason"] = reason
			_rounds.append(_cur.duplicate(true))
			_cur = {}
		_want("manche_decidee", 8)
		_want("apres_manche", 70))
	d.connect("rift_warned", func() -> void: _log("faille_avertit"))
	d.connect("rift_closing_started", func() -> void:
		_log("faille_se_referme")
		if not _cur.is_empty(): _cur["closing"] = _t() - float(_cur["start"]))
	d.connect("braise_lit", func() -> void:
		_log("braise_allumee")
		if not _cur.is_empty(): _cur["braise_lit"] = _t() - float(_cur["start"])
		_want("braise", 30))
	d.connect("gardien_released", func() -> void:
		_log("gardien_sort")
		if not _cur.is_empty(): _cur["gardien_out"] = _t() - float(_cur["start"])
		_want("gardien", 40))
	d.connect("gardien_slain", func(team: String) -> void:
		_log("gardien_tue", {"par": team})
		if not _cur.is_empty(): _cur["gardien_slain"] = team)
	d.connect("overtime_started", func() -> void:
		_log("prolongation")
		if not _cur.is_empty(): _cur["overtime"] = true
		_want("prolongation", 10))
	d.connect("hero_revived", func(team: String) -> void:
		_log("releve", {"equipe": team})
		if not _cur.is_empty(): _cur["revives"] = int(_cur["revives"]) + 1)
	d.connect("match_point", func(team: String) -> void: _log("balle_de_match", {"equipe": team}))
	d.connect("decided", func(w: String, reason: String) -> void:
		_log("partie_finie", {"gagnant": w, "raison": reason, "score": (d.get("score") as Dictionary).duplicate()})
		_end_frame = _frames
		_want("fin", 90)
		_want("fin_ecran", 300))
	Combat.events().damage_taken.connect(_on_damage)
	Combat.events().killed.connect(func(victim: Object, killer: Object) -> void:
		if victim is Node and (victim as Node).get("hero_id") != null:
			_log("heros_tombe", {"victime": _name(victim), "par": _name(killer)})
			if not _cur.is_empty():
				(_cur["deaths"] as Array).append({"t": snappedf(_t() - float(_cur["start"]), 0.01), "victime": _name(victim), "par": _name(killer)})
			_want("mort", 4))


func _on_damage(packet: RefCounted, target: Object) -> void:
	if _cur.is_empty() or not (target is Node):
		return
	var src: Variant = packet.get("source")
	var to_hero := (target as Node).get("hero_id") != null
	var from_hero := src is Node and is_instance_valid(src) and (src as Node).get("hero_id") != null
	if to_hero and from_hero and Director.team_of(src) != Director.team_of(target):
		_cur["hero_hits"] = int(_cur["hero_hits"]) + 1
		_cur["hero_damage"] = float(_cur["hero_damage"]) + float(packet.get("final_damage") if packet.get("final_damage") != null else 0.0)
		if float(_cur["first_contact"]) < 0.0:
			_cur["first_contact"] = snappedf(_t() - float(_cur["start"]), 0.01)
			_log("premier_contact", {"par": _name(src), "sur": _name(target)})
			_want("premier_contact", 3)
	elif from_hero and not to_hero:
		_cur["monster_hits"] = int(_cur["monster_hits"]) + 1


## Demande une vue `delay` images plus tard (film seulement).
func _want(tag: String, delay: int) -> void:
	if _mode == "film":
		_queue.append({"at": _frames + delay, "tag": tag})


func _sample() -> void:
	var heroes: Array = []
	for team in ["rouge", "bleu"]:
		for h: Node3D in _director.call("team_heroes", team):
			var drv := h.get_node_or_null("BotDriver")
			var pilot: Variant = drv.get("pvp_pilot") if drv != null else null
			var hp := float(h.get("health")) / maxf(float(h.get("max_health")), 1.0)
			heroes.append({"h": _name(h), "x": snappedf(h.global_position.x, 0.1), "z": snappedf(h.global_position.z, 0.1),
				"pv": snappedf(hp, 0.01), "mort": bool(h.get("_dead")), "but": str(pilot.get("goal")) if pilot != null else "?"})
	var g: Variant = _director.get("gardien")
	_samples.store_line(JSON.stringify({"t": _t(), "phase": Director.Phase.keys()[int(_director.get("phase"))],
		"manche": int(_director.get("round_index")), "temps_manche": snappedf(float(_director.get("round_time")), 0.1),
		"faille": snappedf(float(_director.get("rift_radius")), 0.1), "braise": (_director.get("braise") as Dictionary).duplicate(),
		"gardien_pv": snappedf(float((g as Node).get("health")), 1.0) if g is Node and is_instance_valid(g) else -1.0,
		"heros": heroes}))


func _process(_d: float) -> bool:
	_frames += 1
	if _director == null:
		_director = _arena.get_node_or_null("ManchesDirector")
		return _frames > 600
	if not _hooked:
		_hook()
		_log("debut", {"mode": _mode})
	var me := _arena.get_node_or_null("Player") as Node3D
	var server: Variant = _director.get("server")
	if me != null and server is Node and not me.has_node("BotDriver") and me.get("slot") != null and int(me.get("slot")) >= 1:
		BotDriver.attach(me, server, int(me.get("slot")))
		_log("heros_du_poste_pilote", {"h": _name(me)})
	if _frames % 60 == 0:
		_sample()
		print("image ", _frames, " ", Time.get_ticks_msec())
	if _mode == "film":
		_film()
	if _end_frame >= 0 and _frames - _end_frame > 360 and _queue.is_empty() and _shot_at < 0:
		_finish()
		return true
	if _frames > MAX_FRAMES:
		_log("trop_long")
		_finish()
		return true
	return false


func _film() -> void:
	if _shot_at >= 0:
		if _frames >= _shot_at:
			var img := root.get_viewport().get_texture().get_image()
			var p := int(_director.get("phase"))
			var file := "%06d_m%d_%s_%s.png" % [_frames, int(_director.get("round_index")), str(Director.Phase.keys()[p]).to_lower(), _shot_tag]
			img.save_png(_out.path_join("vues").path_join(file))
			_render(false)
			_shot_at = -1
		return
	var tag := ""
	for i in _queue.size():
		if int((_queue[i] as Dictionary)["at"]) <= _frames:
			tag = str((_queue[i] as Dictionary)["tag"])
			_queue.remove_at(i)
			break
	if tag == "" and _frames % _every == 0 and _end_frame < 0:
		tag = "suivi"
	if tag != "":
		_render(true)
		_shot_at = _frames + 2   # l'image est dessinée au tour suivant
		_shot_tag = tag


## Rendu allumé ou coupé : la fenêtre ne se dessine plus et ne met plus à jour ses ombres ni ses effets.
func _render(on: bool) -> void:
	RenderingServer.render_loop_enabled = on
	RenderingServer.viewport_set_active(root.get_viewport_rid(), on)


func _finish() -> void:
	if not _cur.is_empty():
		_cur["duration"] = snappedf(_t() - float(_cur["start"]), 0.01)
		_cur["winner"] = "(non finie)"
		_rounds.append(_cur)
	var summary := {"duree_partie_s": _t(), "gagnant": str(_director.get("winner")), "raison": str(_director.get("end_reason")),
		"score": (_director.get("score") as Dictionary).duplicate(), "manches": _rounds}
	var f := FileAccess.open(_out.path_join("bilan.json"), FileAccess.WRITE)
	f.store_string(JSON.stringify(summary, "  "))
	f.close()
	_events.close()
	_samples.close()
	print("BILAN ", JSON.stringify(summary))
