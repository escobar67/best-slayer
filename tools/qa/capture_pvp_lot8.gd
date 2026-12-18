extends SceneTree
## Captures du lot 8 du Débordement (Story PVP-LOT8), depuis la caméra de jeu, en français, sans mode daltonien
## (réglages forcés en mémoire). Un seul lancement, scènes dans l'ordre du temps de partie :
##   VK_ICD_FILENAMES=/opt/lavapipe/lvp_icd.json BEST_SLAYER_LANG=fr xvfb-run -a -s "-screen 0 1600x900x24" <godot> \
##     --path . --rendering-driver vulkan --resolution 1600x900 --audio-driver Dummy -s res://tools/qa/capture_pvp_lot8.gd \
##     -- [scènes séparées par des virgules] [dossier]
## Scènes :
##   guide_debut       la première consigne de la première partie (« Défendez votre Fanal… »), profil neuf en mémoire ;
##   miniboss_annonce  l'équipe adverse (bots bleus) envoie le mini-boss chez nous : faisceau, gerbes, bandeau, consigne ;
##   miniboss_arrive   le Fissureur géant sorti de terre dans notre moitié ;
##   meute_couloir0    une Meute bleue envoyée sur le couloir 0 (z = 0), celui du Fanal rouge : elle doit naître DEVANT
##                     lui (vers le mur central), jamais derrière ni dans ses étriers (régression du 2026-12-18).
## Fichiers : <dossier>/pvp-lot8-<scène>.png (défaut : production/qa/evidence/pvp-lot8/).

const Guide := preload("res://src/ui/pvp/pvp_guide_model.gd")

## Horloge du mode de chaque scène : début de partie ; 6:40, mini-boss ouvert (6:00) et Brèches fermées.
const OFFSETS := {"guide_debut": 0.0, "miniboss_annonce": 400.0, "miniboss_arrive": 400.0, "meute_couloir0": 400.0}
## Place du héros rouge pour « meute_couloir0 » : de 3/4 avant, entre le mur central et son Fanal.
const PACK_STAND := Vector3(-20.0, 0.1, 13.0)
## Point visé : entre le Fanal (x = −24) et la Meute, pour lire de profil devant / derrière.
const PACK_LOOK := Vector3(-20.0, 0.0, 0.0)
## Tangage de la caméra pour « meute_couloir0 » (°) : assez plongeant pour lire où la Meute naît par rapport au Fanal.
const PACK_PITCH_DEG := -20.0
## Recul du héros depuis le point de sortie, vers son Fanal (m) : le mini-boss et le héros dans le même cadre.
const STEP_BACK_M := 9.0
## Cadrage de l'arrivée : tangage de la caméra (°) et décalage de lacet (rad) pour dégager le point de sortie du héros.
const PITCH_DEG := -14.0
const YAW_OFFSET := 0.22

var _arena: Node
var _frames := 0
var _out := ""
var _list: PackedStringArray = []
var _index := 0
var _scene := ""
var _t0 := -1
var _sent := false
var _incoming := {}
var _arrived_at := -1.0


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	_list = (args[0] if args.size() > 0 else "guide_debut,miniboss_annonce,miniboss_arrive").split(",")
	_scene = _list[0]
	_out = args[1] if args.size() > 1 else "res://production/qa/evidence/pvp-lot8/"
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(_out))
	TranslationServer.set_locale("fr")
	var settings := root.get_node_or_null("Settings")
	if settings != null and settings.get("gameplay") is Dictionary:
		(settings.get("gameplay") as Dictionary)["colorblind_mode"] = "none"
	var sc: PackedScene = load("res://src/levels/pvp/debordement_arena.tscn")
	_arena = sc.instantiate()
	_arena.set("pvp_clock_offset_s", float(OFFSETS.get(_scene, 0.0)))
	root.add_child(_arena)


func _shot() -> void:
	var img := root.get_viewport().get_texture().get_image()
	var file := "pvp-lot8-%s.png" % _scene
	img.save_png(ProjectSettings.globalize_path(_out.path_join(file)))
	print("capture ", file)


func _process(_d: float) -> bool:
	_frames += 1
	if _frames % 30 == 0:
		print("image ", _frames)
	var lvl := _arena.get_node_or_null("LevelUpUI")
	if lvl is CanvasLayer:
		(lvl as CanvasLayer).visible = false
	var director := _arena.get_node_or_null("DebordementDirector")
	var hud := _arena.get_node_or_null("DebordementHud")
	if director == null or hud == null or _frames < 40:
		return _frames > 3000
	if _t0 < 0:
		_t0 = _frames
		_enter(director, hud)
	var f := _frames - _t0
	var me := _arena.get_node_or_null("Player") as Node3D
	if me != null and me.get("max_health") != null:
		me.set("health", me.get("max_health"))   # le héros reste debout pendant les captures
	var ready := false
	match _scene:
		"guide_debut":
			var lines: Array = (hud.get("feed") as RefCounted).call("lines", "guide")
			if lines.is_empty():
				_t0 = _frames
			ready = not lines.is_empty() and f >= 8   # la plaque a fini son fondu d'entrée
		"miniboss_annonce", "miniboss_arrive":
			_clear_half()
			if not _sent:
				_sent = true
				director.call("request_send", "bleu", "miniboss", "", _bleu_slot(director))
			if not _incoming.is_empty() and me != null:
				# le héros en retrait, la caméra tournée vers le point de sortie (léger décalage : le héros ne le cache pas)
				me.global_position = _stand_point(director)
				me.set("velocity", Vector3.ZERO)
				var to: Vector3 = (_incoming["pos"] as Vector3) - me.global_position
				var arm := me.get("spring_arm") as Node3D
				if arm != null:
					arm.rotation.x = deg_to_rad(PITCH_DEG)
				var pivot := me.get("pivot") as Node3D   # lacet de la caméra en monde (la caméra regarde vers −Z)
				if pivot != null:
					var r := pivot.global_rotation
					pivot.global_rotation = Vector3(r.x, atan2(-to.x, -to.z) + YAW_OFFSET, r.z)
			var fx := _arena.find_child("PvpMinibossArrival", true, false)
			if _scene == "miniboss_annonce":
				ready = fx != null and float(fx.get("t")) >= 0.62 * float(fx.get("duration"))
			else:
				var boss := _miniboss()
				if boss != null and _arrived_at < 0.0:
					_arrived_at = float(director.call("clock"))
				ready = _arrived_at >= 0.0 and float(director.call("clock")) - _arrived_at >= 0.7
	if _scene == "meute_couloir0":
		_clear_half()
		if not _sent:
			_sent = true
			(director.get("_send_index") as Dictionary)["bleu"] = 0   # couloir 0 : z = 0, celui du Fanal
			print("envoi meute : ", director.call("request_send", "bleu", "pack", "", _bleu_slot(director)))
		if me != null:
			me.global_position = PACK_STAND
			me.set("velocity", Vector3.ZERO)
			var to := PACK_LOOK - PACK_STAND
			var arm := me.get("spring_arm") as Node3D
			if arm != null:
				arm.rotation.x = deg_to_rad(PACK_PITCH_DEG)
			var pivot := me.get("pivot") as Node3D
			if pivot != null:
				var r := pivot.global_rotation
				pivot.global_rotation = Vector3(r.x, atan2(-to.x, -to.z), r.z)
		var pack := _sent_pack()
		if not pack.is_empty() and _arrived_at < 0.0:
			_arrived_at = float(director.call("clock"))
			for e: Node3D in pack:
				print("monstre envoyé à ", e.global_position)
		ready = _arrived_at >= 0.0 and float(director.call("clock")) - _arrived_at >= 0.4
	if ready or f > 900:
		_shot()
		_index += 1
		if _index >= _list.size():
			return true
		_scene = _list[_index]
		_t0 = -1
	return _frames > 9000


func _enter(director: Node, hud: Node) -> void:
	if _scene == "miniboss_arrive" and _sent:
		return   # suite de « miniboss_annonce », quelques secondes plus tard
	var server: Node = director.get("server")
	var pace := float(server.call("pace_clock")) if is_instance_valid(server) else 0.0
	director.set("clock_offset_s", float(OFFSETS.get(_scene, 0.0)) - pace)
	director.set("auto_send_teams", [] as Array[String])
	var cfg: Dictionary = (hud.get("cfg") as Dictionary).get("guide", {})
	match _scene:
		"guide_debut":
			hud.set("guide", Guide.new(cfg, []))   # première partie : aucune consigne encore vue
		_:
			# le joueur a déjà vu les autres consignes : seule celle du mini-boss reste à montrer
			var seen: Array = []
			for h: Dictionary in cfg.get("hints", []):
				if str(h.get("id", "")) != "miniboss":
					seen.append(Guide.flag_of(str(h.get("id", ""))))
			hud.set("guide", Guide.new(cfg, seen))
			var bank: Dictionary = (director.get("state") as RefCounted).get("rancune")
			bank["bleu"] = 120.0
			bank["rouge"] = 18.0
			director.connect("miniboss_incoming", func(sender: String, target: String, pos: Vector3, delay_s: float) -> void:
				_incoming = {"sender": sender, "target": target, "pos": pos, "delay": delay_s})


## Emplacement d'un héros bleu (le demandeur) : son allié bot confirme l'envoi après `confirm.bot_delay_s`.
func _bleu_slot(director: Node) -> int:
	for h: Node in director.call("_team_heroes", "bleu", false):
		return int(h.get("slot")) if h.get("slot") != null else 0
	return 0


## Place du héros : en retrait du point de sortie, en biais du côté du Fanal.
func _stand_point(_director: Node) -> Vector3:
	var pos: Vector3 = _incoming["pos"]
	# en biais, du côté du Fanal : le mini-boss devant elle, le mur central derrière lui (signe de x = moitié visée)
	var dir := Vector3(signf(pos.x) * 0.55, 0.0, 0.84).normalized()
	return Vector3(pos.x, 0.1, pos.z) + dir * STEP_BACK_M


## Les monstres de vague de notre moitié sont retirés : le mini-boss se lit seul dans le cadre.
func _clear_half() -> void:
	for e: Node in get_nodes_in_group("enemy"):
		if str(e.get_meta("pvp_zone", "")) == "rouge" and not e.has_meta("pvp_sent_by") and not e.is_in_group("boss"):
			e.queue_free()


func _miniboss() -> Node:
	for e: Node in get_nodes_in_group("enemy"):
		if bool(e.get_meta("pvp_miniboss", false)) and str(e.get_meta("pvp_zone", "")) == "rouge":
			return e
	return null


## Monstres envoyés par les bleus dans notre moitié (la Meute de « meute_couloir0 »).
func _sent_pack() -> Array:
	var out: Array = []
	for e: Node in get_nodes_in_group("enemy"):
		if e is Node3D and e.has_meta("pvp_sent_by") and str(e.get_meta("pvp_zone", "")) == "rouge":
			out.append(e)
	return out
