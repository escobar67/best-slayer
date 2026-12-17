extends SceneTree
## Captures du HUD PvP du Débordement (lot 5, Story PVP-LOT5 ; HUD PvP v2 allégé du 2026-12-17), depuis la caméra de jeu, en
## français, sans mode daltonien (réglages forcés en mémoire, rien n'est enregistré). Une scène par lancement :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . \
##     --rendering-driver vulkan --audio-driver Dummy --resolution 1600x900 -s res://tools/qa/capture_pvp_hud.gd \
##     -- <scènes séparées par des virgules, dans l'ordre du temps> [dossier]
## Scènes : debut, breche, menu, confirmation, debordement (ligne courte du débordement), debordement_repli (après la
## ligne, à lancer juste après debordement), boss, mort_subite (malédiction Chair lourde subie : pastille près de la vie)
## (toutes par défaut, un seul lancement).
## Fichiers : <dossier>/pvp-hud-<scène>.png (défaut : production/qa/evidence/pvp-hud/)

## Horloge de départ (s) de chaque scène : Brèche de 2:30, boss commun de 11:30 (départ à 11:20 : l'horloge est remise
## en place après 40 images ; un boss sorti avant serait retiré), mort subite à 15:00.
const OFFSETS := {"debut": 20.0, "menu": 200.0, "breche": 148.0, "boss": 680.0, "debordement": 400.0,
	"mort_subite": 1010.0, "confirmation": 200.0}
const FAUCHEUR := {"type": "faucheur", "elite": false, "affix": ""}

var _arena: Node
var _frames := 0
var _out := ""
var _scene := "debut"
var _t0 := -1
var _boss_up := false
## Image où le bandeau d'alerte du débordement est apparu (-1 = pas encore).
var _alert_at := -1
## Place de départ du héros (devant sa Foreuse, face au mur central).
var _home := Vector3.INF
## Scènes à capturer dans ce lancement, dans l'ordre du temps de partie.
var _list: PackedStringArray = []
var _index := 0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_list = (args[0] if args.size() > 0 else "debut,breche,menu,confirmation,debordement,debordement_repli,boss,mort_subite").split(",")
	_scene = _list[0]
	_out = args[1] if args.size() > 1 else "res://production/qa/evidence/pvp-hud/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	TranslationServer.set_locale("fr")
	var settings := root.get_node_or_null("Settings")
	if settings != null and settings.get("gameplay") is Dictionary:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var game_data := load("res://src/core/game_data.gd") as GDScript
	game_data.call("reload_if_loaded")
	var sc: PackedScene = load("res://src/levels/pvp/debordement_arena.tscn")
	_arena = sc.instantiate()
	_arena.set("pvp_clock_offset_s", float(OFFSETS.get(_scene, 20.0)))
	root.add_child(_arena)


func _shot() -> void:
	var img := root.get_viewport().get_texture().get_image()
	var file := "pvp-hud-%s.png" % _scene
	img.save_png(ProjectSettings.globalize_path(_out.path_join(file)))
	print("capture ", file)


func _hide_levelup() -> void:
	var n := _arena.get_node_or_null("LevelUpUI")
	if n is CanvasLayer:
		(n as CanvasLayer).visible = false
	elif n is CanvasItem:
		(n as CanvasItem).visible = false


func _process(_d: float) -> bool:
	_frames += 1
	if _frames % 30 == 0:
		print("image ", _frames)
	_hide_levelup()
	var director := _arena.get_node_or_null("DebordementDirector")
	var hud := _arena.get_node_or_null("DebordementHud")
	if director == null or hud == null or _frames < 40:
		return _frames > 3000
	if _t0 < 0:
		_t0 = _frames
		_enter(director, hud)
	var f := _frames - _t0
	var ready := f >= _delay()
	var me := _arena.get_node_or_null("Player") as Node3D
	if me != null and me.get("max_health") != null:
		me.set("health", me.get("max_health"))   # le héros reste debout pendant les captures
	if me != null and _home == Vector3.INF:
		_home = me.global_position
	if _scene.begins_with("debordement") or _scene == "mort_subite":
		# cadrage : le héros reste à sa place de départ, la horde est figée devant lui (ni dans la caméra ni sur lui)
		if me != null:
			me.global_position = _home
		for e: Node in get_nodes_in_group("enemy"):
			if e.has_meta("pvp_capture"):
				e.set_physics_process(false)
			elif str(e.get_meta("pvp_zone", "")) == "rouge" and not e.is_in_group("boss"):
				e.queue_free()   # les monstres de vague, eux, viendraient se coller à la caméra
	# ligne courte du débordement (HUD PvP v2 : zone « breach », sous le bandeau du haut)
	var alert_up := (((hud.get("feed") as RefCounted).call("lines", "breach")) as Array).any(func(e: Dictionary) -> bool:
		return str(e.get("kind", "")) == "overflow")
	match _scene:
		"debordement":
			# la ligne « notre moitié déborde » ne reste que 2 s : on la saisit dès qu'elle est fondue
			if alert_up and _alert_at < 0:
				_alert_at = _frames
			ready = _alert_at >= 0 and _frames - _alert_at >= 4
		"debordement_repli":
			ready = not alert_up and f >= 8
		"breche":
			if not bool(director.call("breach_open")):
				_t0 = _frames
			ready = bool(director.call("breach_open")) and f >= 6   # le message d'ouverture est encore à l'écran
		"boss":
			var cb: Node = director.get("centre_boss")
			var p := _arena.get_node_or_null("Player") as Node3D
			if p != null and f < 20:
				p.global_position = Vector3(-7.5, 0.1, 2.5)
			var up := cb != null and bool(cb.call("alive")) and int((cb.get("boss") as Node).get("state")) != 0
			if _boss_up and p != null:
				p.global_position = Vector3(_home.x * 0.72, _home.y, 5.0)   # hors de la fosse, le boss devant
			if up and not _boss_up:
				_boss_up = true
				_t0 = _frames
				(cb.get("damage") as Dictionary)["rouge"] = 620.0
				(cb.get("damage") as Dictionary)["bleu"] = 380.0
			ready = _boss_up and _frames - _t0 >= 75   # la carte-titre du boss est passée
	if ready or f > 400:
		_shot()
		_index += 1
		if _index >= _list.size():
			return true
		_scene = _list[_index]
		_t0 = -1
	return _frames > 9000


## Entre dans la scène `_scene` : l'horloge du mode saute à son heure (les scènes se suivent dans l'ordre du temps).
func _enter(director: Node, hud: Node) -> void:
	var server: Node = director.get("server")
	if _scene == "debordement_repli":
		return   # même scène que « debordement », quelques secondes plus tard
	var pace := float(server.call("pace_clock")) if is_instance_valid(server) else 0.0
	director.set("clock_offset_s", float(OFFSETS.get(_scene, 20.0)) - pace)
	hud.call("open_menu", false)
	director.call("cancel_pending", "rouge")
	_setup(director, hud)


func _delay() -> int:
	match _scene:
		"debordement", "mort_subite":
			return 55   # les monstres sortent de leur repère (≈ 3 s de jeu ; le rendu logiciel fait 8 ticks par image)
		"confirmation":
			return 3   # avant la confirmation du bot allié (1 s de jeu)
	return 30


func _on_spawned(e: Node) -> void:
	if e.has_meta("pvp_sent_by") or str(e.get_meta("pvp_zone", "")) != "rouge":
		return
	if _scene.begins_with("debordement") or _scene == "mort_subite":
		e.set_meta("pvp_capture", true)


func _setup(director: Node, hud: Node) -> void:
	var manager := _arena.get_node("WaveManager")
	if not manager.is_connected("enemy_spawned", _on_spawned):
		manager.connect("enemy_spawned", _on_spawned)
	var bank: Dictionary = (director.get("state") as RefCounted).get("rancune")
	match _scene:
		"menu", "confirmation":
			director.set("auto_send_teams", [] as Array[String])
			bank["rouge"] = 64.0
			hud.call("open_menu", true)
			hud.set("_cursor", 0)
			for i in 4:
				hud.call("move_cursor", 1)   # Champion
			hud.set("_affix", "blinde")
			if _scene == "confirmation":
				# Champion à 40 Rancune (son prix vers la vague 8) : au-delà de 30, l'allié doit confirmer
				var deb: Dictionary = (director.get("deb") as Dictionary).duplicate(true)
				(deb["troll_costs"] as Dictionary)["champion"] = 40
				director.set("deb", deb)
				(director.get("state") as RefCounted).set("cfg", deb)
				hud.call("send_selected")
		"debordement":
			bank["rouge"] = 23.0
			var wm := _arena.get_node("WaveManager")
			for i in 27:
				var e := FAUCHEUR.duplicate()
				e["_zone"] = "rouge"
				e["_capture"] = true
				wm.call("spawn_pvp", e, _horde_spot(i, 27))
		"mort_subite":
			bank["rouge"] = 41.0
			# l'adversaire nous maudit (Chair lourde) : la pastille de malédiction s'affiche près de la barre de vie
			bank["bleu"] = 400.0
			director.call("request_send", "bleu", "curse_heavy", "", 0)
			var f: Node = director.call("foreuse", "rouge")
			var g: Node = director.call("foreuse", "bleu")
			f.set("health", float(f.get("max_health")) * 0.46)
			g.set("health", float(g.get("max_health")) * 0.31)
			var wm := _arena.get_node("WaveManager")
			for i in 22:
				var e := FAUCHEUR.duplicate()
				e["_zone"] = "rouge"
				e["_capture"] = true
				wm.call("spawn_pvp", e, _horde_spot(i, 22))
		"debut":
			bank["rouge"] = 6.0
		"boss":
			for e: Node in get_nodes_in_group("enemy"):
				if not e.has_meta("pvp_centre"):   # le boss commun peut déjà être sorti (Brèche ouverte à l'horloge de départ)
					e.queue_free()   # la horde de la scène précédente ne couvre pas le boss


## Place du monstre `i` de la horde de capture : trois rangs en éventail, 7 à 13 m devant le héros (vers le mur).
func _horde_spot(i: int, count: int) -> Vector3:
	var per_row := ceili(float(count) / 3.0)
	var row := i / per_row
	var col := i % per_row
	var toward := -signf(_home.x) if _home != Vector3.INF else 1.0
	var base := _home if _home != Vector3.INF else Vector3(-22.0, 0.1, 0.0)
	return Vector3(base.x + toward * (7.0 + 3.0 * float(row)), 0.1, (float(col) - float(per_row - 1) * 0.5) * 2.4)
