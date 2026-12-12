extends SceneTree
## Captures des boss épiques depuis la caméra de jeu (2026-12-03) : entrée (carte-titre, barre qui se remplit),
## combat (traîne de dégâts), changement de phase, boss final à 3 phases.
## Linux : xvfb-run -a -s "-screen 0 1600x900x24" <godot> --path . --rendering-driver opengl3 --resolution 1600x900 \
##   -s res://tools/qa/capture_boss_epique.gd [-- <dossier>]
## Windows : "<Godot_v4.7.2-stable_win64_console.exe>" --path . -s res://tools/qa/capture_boss_epique.gd
## 2026-12-09 (audit extérieur du 2026-12-08 : image 6 sans boss, héros mort deux fois) : le héros ne subit plus rien
## (comme au hub), les ennemis ordinaires sont retirés avant chaque boss, l'offre de récompense est vraiment choisie, et la dernière image
## n'est prise que si le boss final est vivant à l'écran (sinon le journal dit « ECHEC »).

var OUT := "res://production/qa/evidence/boss-epique-2026-12-03/"


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if args.size() > 0:
		OUT = "res://production/qa/evidence/%s/" % args[0]
	DirAccess.make_dir_recursive_absolute(ProjectSettings.globalize_path(OUT))
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	img.convert(Image.FORMAT_RGB8)
	var err := img.save_jpg(ProjectSettings.globalize_path(OUT + name), 0.9)
	print("SHOT ", name, " ", err, " ", img.get_size())


func _hit(boss: Node, player: Node3D, dmg: float) -> void:
	var combat := load("res://src/gameplay/combat/combat.gd")
	combat.call("hit", boss, dmg, player.global_position, 0.0, {"team": "hero", "tag": "finisher"})


func _boss(wm: Node, player: Node3D, id: String, final: bool) -> Node3D:
	wm.set("_boss_is_final", final)
	wm.call("_spawn_boss", id, 1.0, 1.0, 1)
	var boss := wm.get("boss") as Node3D
	boss.global_position = player.global_position + Vector3(0.0, 0.0, -11.0)
	return boss


## Fige les animations de la carte (rendu logiciel lent : sans ça, elle est déjà en train de s'effacer).
func _freeze_card(on: bool) -> void:
	for n in root.find_children("*", "Control", true, false):
		if n.has_method("show_intro"):
			for key in ["_tween", "_bars_tween"]:
				var t := n.get(key) as Tween
				if t != null and t.is_valid():
					t.set_speed_scale(0.0 if on else 1.0)


func _run() -> void:
	change_scene_to_file("res://src/levels/arena/arena.tscn")
	await _wait(40)
	var wm := current_scene.get_node("WaveManager")
	var player := get_first_node_in_group("player") as Node3D
	# Le héros est un caméraman : il ne meurt pas (sinon la caméra de K.O. filme le sol au lieu du boss)
	player.set("hub_mode", true)
	_clear_adds()
	var boss := _boss(wm, player, "contremaitre", false)
	await _wait(4)
	_freeze_card(true)
	await _wait(2)
	await _shot("1-entree-carte-titre.jpg")
	_freeze_card(false)
	await _wait(40)
	await _shot("2-entree-barre-pleine.jpg")
	await _wait(90)
	var mx := float(boss.get("max_health"))
	_hit(boss, player, mx * 0.12)
	await _wait(4)
	_hit(boss, player, mx * 0.12)
	await _wait(1)
	await _shot("3-combat-traine-de-degats.jpg")
	_hit(boss, player, mx * 0.4)
	await _wait(4)
	_freeze_card(true)
	await _wait(2)
	await _shot("4-phase-2-carte.jpg")
	_freeze_card(false)
	await _wait(60)
	await _shot("5-phase-2-barre.jpg")
	boss.call("_die", true)
	# L'offre de récompense du boss met le jeu en pause et peut s'ouvrir après la séquence de mort (audit du
	# 2026-12-12 : l'image 6 montrait « Récompense du boss ! ») : attendre puis refermer toutes les offres en file
	for i in 12:
		await _wait(10)
		_close_offers()
	_clear_adds()
	await _wait(30)
	boss = _boss(wm, player, "grand_recycleur", true)
	await _wait(90)
	mx = float(boss.get("max_health"))
	_hit(boss, player, mx * 0.4)
	await _wait(60)
	_hit(boss, player, mx * 0.05)
	await _wait(30)
	_close_offers()
	await _wait(10)
	var alive := is_instance_valid(boss) and not bool(boss.get("is_dead"))
	var in_view := alive and (player.get("camera") as Camera3D).is_position_in_frustum(boss.global_position + Vector3.UP * 2.0)
	# Le boss dans le cône de la caméra ne suffit pas : aucun écran ne doit le recouvrir (offre, pause)
	var covered := _offer_open() or paused
	var seen := in_view and not covered
	print("BOSS ", "OK" if seen else "ECHEC", " boss final vivant=%s dans le champ=%s écran par-dessus=%s" % [alive, in_view, covered])
	await _shot("6-final-3-phases.jpg")
	quit(0 if seen else 1)


## Vrai si une offre (montée de niveau, récompense) est ouverte par-dessus le jeu.
func _offer_open() -> bool:
	var offer := current_scene.get_node_or_null("LevelUpUI")
	return offer != null and bool(offer.get("_open"))


## Referme toutes les offres ouvertes (première carte choisie) et relance le jeu mis en pause par elles.
func _close_offers() -> void:
	var offer := current_scene.get_node_or_null("LevelUpUI")
	var guard := 0
	while offer != null and bool(offer.get("_open")) and guard < 10:
		offer.set("_opened_ms", -100000)
		offer.call("_pick", 0)
		guard += 1
	paused = false


## Retire les ennemis ordinaires (une vague a pu partir pendant le chargement) : les images montrent le boss.
func _clear_adds() -> void:
	for e in get_nodes_in_group("enemy"):
		if not e.is_in_group("boss"):
			e.queue_free()
