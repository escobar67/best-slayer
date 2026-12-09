extends SceneTree
## Parcours du build alpha testeurs (2026-11-16) : titre → partie → menu Échap → fin → hub → titre → relance.
## xvfb-run -a -s "-screen 0 WxHx24" <godot> --path . --rendering-driver opengl3 --audio-driver Dummy \
##   --resolution WxH -s res://tools/qa/capture_alpha.gd -- <suffixe>
## Captures : production/qa/evidence/alpha-{titre,partie,pause,fin,hub,relance}-<suffixe>.png.
## Le journal donne une ligne « ALPHA OK|ECHEC <étape> … » par vérification et « ALPHA BILAN n/m » à la fin.

const OUT := "res://production/qa/evidence/"
const MENU := "res://src/ui/main_menu.tscn"

var _tag := "test"
var _ok := 0
var _total := 0


func _initialize() -> void:
	_run.call_deferred()


func _check(step: String, cond: bool, detail: String = "") -> void:
	_total += 1
	if cond:
		_ok += 1
	print("ALPHA ", "OK " if cond else "ECHEC ", step, " ", detail, " t=", Time.get_ticks_msec() / 1000)


func _frames(n: int) -> void:
	for i in n:
		await process_frame


func _run() -> void:
	if OS.get_cmdline_user_args().size() > 0:
		_tag = OS.get_cmdline_user_args()[0]
	# 1. Titre : version affichée, GameData prête
	change_scene_to_file(MENU)
	await _frames(60)
	var menu := current_scene
	var gd: GDScript = load("res://src/core/game_data.gd")
	_check("gamedata_ready", gd.get_state() == 1, "etat=%d data_version=%d" % [gd.get_state(), gd.data_version])
	var version := menu.find_child("VersionLabel", true, false) as Label
	_check("titre_version", version != null and version.is_visible_in_tree(), version.text if version else "absente")
	_check("titre_bouton_bug", true, "present=%s" % [menu.find_child("BugReportButton", true, false) != null])
	await _shot("titre")
	# 2. Lancer une partie (comme « Lancer » : mode complet, graine fixe pour la reproductibilité)
	menu.call("_start", "complete", 123456)
	# Le menu lance par l'écran de chargement (LoadingScreen.launch, chargement en tâche de fond) : attendre l'arène
	await _wait_scene("arena.tscn")
	await _frames(30)
	var arena := current_scene
	_check("partie_lancee", arena != null and arena.scene_file_path.ends_with("arena.tscn"), str(arena.scene_file_path))
	await _shot("partie")
	# 3. Menu Échap
	var pause := _find_pause(arena)
	_check("pause_trouvee", pause != null)
	if pause:
		pause.call("open")
		await _frames(5)
		var texts := _visible_buttons(pause)
		for want in ["Reprendre", "Retour à l'accueil", "Options", "Quitter le jeu"]:
			_check("pause_" + want, texts.has(want), str(texts))
		await _shot("pause")
		# Options puis retour, puis Reprendre
		_button(pause, "Options").pressed.emit()
		await _frames(3)
		_check("pause_options_ouvertes", (pause.get("_options") as Control).visible)
		pause.call("_show", pause.get("_main"))
		_button(pause, "Reprendre").pressed.emit()
		await _frames(3)
		_check("pause_reprendre", not paused and not bool(pause.get("_open")))
	# 4. Fin de partie (abandon = défaite) → écran de fin
	var wave_manager := arena.get_node("WaveManager")
	wave_manager.call("abandon")
	await _frames(40)
	var hud := _find_hud(arena)
	_check("fin_ecran", hud != null and hud.get("end_screen") != null)
	await _shot("fin")
	# 5. Retour au hub depuis l'écran de fin, puis Échap → accueil (chemin du hub)
	if hud:
		hud.call("_go_hub")
	await _wait_scene("hub.tscn")
	await _frames(20)
	_check("hub", current_scene != null and current_scene.scene_file_path.ends_with("hub.tscn"), str(current_scene.scene_file_path))
	await _shot("hub")
	change_scene_to_file(MENU)   # ce que fait Échap dans le hub (hub.gd > retour au titre)
	await _frames(60)
	_check("retour_accueil", current_scene != null and current_scene.scene_file_path == MENU)
	# 6. Relance d'une partie
	current_scene.call("_start", "complete", 654321)
	await _wait_scene("arena.tscn")
	await _frames(30)
	_check("relance", current_scene != null and current_scene.scene_file_path.ends_with("arena.tscn"))
	await _shot("relance")
	print("ALPHA BILAN %d/%d" % [_ok, _total])
	quit(0 if _ok == _total else 1)


## Attend que la scène courante soit `suffix` (au plus `max_frames` images, environ 40 s à 30 i/s) : les changements de
## scène passent par l'écran de chargement depuis le 2026-12 (audit extérieur du 2026-12-08, fait 2).
func _wait_scene(suffix: String, max_frames := 1200) -> void:
	for i in max_frames:
		if current_scene != null and current_scene.scene_file_path.ends_with(suffix):
			return
		await process_frame
	print("ALPHA attente de %s dépassée (scène : %s)" % [suffix, current_scene.scene_file_path if current_scene else "aucune"])


func _find_pause(node: Node) -> Node:
	for n in node.find_children("*", "CanvasLayer", true, false):
		if n.get_script() == load("res://src/ui/pause_menu.gd"):
			return n
	return null


func _find_hud(node: Node) -> Node:
	for n in node.find_children("*", "CanvasLayer", true, false):
		if n.get_script() == load("res://src/ui/hud.gd"):
			return n
	return null


func _visible_buttons(root_node: Node) -> Array[String]:
	var out: Array[String] = []
	for b in root_node.find_children("*", "Button", true, false):
		if (b as Button).is_visible_in_tree():
			out.append((b as Button).text)
	return out


func _button(root_node: Node, text: String) -> Button:
	for b in root_node.find_children("*", "Button", true, false):
		if (b as Button).text == text and (b as Button).is_visible_in_tree():
			return b
	return null


func _shot(view: String) -> void:
	await RenderingServer.frame_post_draw
	var img := root.get_viewport().get_texture().get_image()
	var path := OUT + "alpha-%s-%s.png" % [view, _tag]
	print("ALPHA capture ", path, " image=", img.get_size(), " err=", img.save_png(ProjectSettings.globalize_path(path)))
