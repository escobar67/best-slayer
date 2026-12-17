extends SceneTree
## Captures de l'écran du Forgeron (refonte du 2026-11-13), depuis le jeu, pendant une pause entre deux vagues.
## Arguments après « -- » : étiquette (ex. « avant », « apres »), puis variante facultative :
##   (aucune)    les quatre héros, arme au rang 1, 400 or / 12 ferrite / 1 os (usage d'origine) ;
##   mutations   Fantassin et Brèche, arme au rang 2 : mutations débloquées (Brèche : une déjà active) ;
##   pauvre      Fantassin, 20 or et 0 ferrite : achats impossibles, motif affiché ;
##   maitrise    Sévère, une voie au maximum et deux mutations actives (cartes « Maîtrisée » / « Active ») ;
##   tout        toutes les variantes ci-dessus ;
##   objets      onglet Objets v3 (2026-12-15), en français : trois objets et 3 sèves, puis un objet enchanté, puis sans objet ;
##   v3          fiche v3 de l'onglet Arme (2026-12-14), en français : Fantassin au rang 1, puis rang 2 (mutations).
## La résolution vient de --resolution.
## Linux :
##   xvfb-run -a -s "-screen 0 1920x1080x24" <godot> --path . --rendering-driver opengl3 --resolution 1920x1080 \
##     --audio-driver Dummy -s res://tools/qa/capture_forge_ecran.gd -- apres [variante]
## Fichiers : production/qa/evidence/forge-ecran-<étiquette>[-<variante>]-<héros>-<largeur>x<hauteur>-2026-11-13.png

const OUT := "res://production/qa/evidence/"
const DATE := "2026-11-13"
const ARENA := "res://src/levels/arena/arena.tscn"
const HEROES := ["fantassin", "breche", "severe", "demain_9"]

var _label := "capture"
var _variant := ""


func _initialize() -> void:
	var args := OS.get_cmdline_user_args()
	if not args.is_empty():
		_label = str(args[0])
	if args.size() > 1:
		_variant = str(args[1])
	_run.call_deferred()


func _wait(n: int) -> void:
	for i in n:
		await process_frame


func _shot(name: String) -> void:
	await process_frame
	await process_frame
	var img := root.get_viewport().get_texture().get_image()
	var file := "forge-ecran-%s-%s-%dx%d-%s.png" % [_label, name, img.get_width(), img.get_height(), DATE]
	print("SHOT ", file, " ", img.save_png(ProjectSettings.globalize_path(OUT + file)))


func _run() -> void:
	if _variant == "objets":
		TranslationServer.set_locale("fr")
		await _objets(true)
		await _objets(false)
		quit()
		return
	if _variant == "v3":
		TranslationServer.set_locale("fr")
		await _forge("fantassin", "v3-fantassin", func(first: String) -> Dictionary:
			return {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 1}})
		await _forge("fantassin", "v3-mutations", func(first: String) -> Dictionary:
			return {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 2}, "mutations": ["tranchant"]})
		quit()
		return
	if _variant == "" or _variant == "tout":
		for hero in HEROES:
			await _forge(hero, hero, func(first: String) -> Dictionary:
				return {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 1}})
	if _variant == "mutations" or _variant == "tout":
		await _forge("fantassin", "mutations-fantassin", func(first: String) -> Dictionary:
			return {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 2}})
		await _forge("breche", "mutations-breche", func(first: String) -> Dictionary:
			return {"gold": 400, "ferrite": 12, "bones": 1, "tracks": {first: 2}, "mutations": ["tranchant"]})
	if _variant == "pauvre" or _variant == "tout":
		await _forge("fantassin", "pauvre-fantassin", func(first: String) -> Dictionary:
			return {"gold": 20, "ferrite": 0, "bones": 0, "tracks": {first: 1}})
	if _variant == "maitrise" or _variant == "tout":
		await _forge("severe", "maitrise-severe", func(_first: String) -> Dictionary:
			return {"gold": 900, "ferrite": 30, "bones": 2, "tracks": {"braise": 3, "tessons": 1},
				"mutations": ["tranchant", "resonance"]})
	quit()


## Ouvre le Forgeron de `hero` avec la forge `forge_for.call(première voie)` et enregistre la capture `shot`.
func _forge(hero: String, shot: String, forge_for: Callable) -> void:
	root.get_node("MatchSettings").set("hero", hero)
	change_scene_to_file(ARENA)
	await _wait(45)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	var first := str((server.call("forge_offer")["tracks"] as Array)[0]["id"])
	server.call("restore", {"forge": forge_for.call(first)})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(20)
	await _shot(shot)
	shop.call("_close")
	await _wait(5)


## Onglet Objets v3 : `with_items` pose trois objets et 3 sèves (captures « objets » puis « objets-enchante »), sinon aucun (« objets-vide »).
func _objets(with_items: bool) -> void:
	root.get_node("MatchSettings").set("hero", "fantassin")
	change_scene_to_file(ARENA)
	await _wait(45)
	var player := get_first_node_in_group("player") as CharacterBody3D
	player.set("_hurt_left", 9999.0)
	var director: Node = current_scene.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	var server: Node = current_scene.get_node("MatchServer")
	if with_items:
		var ItemDB := load("res://src/gameplay/progression/item_database.gd")
		for id: String in ["lame_aiguisee", "bottes_legeres", "coeur_robuste"]:
			for item: Dictionary in ItemDB.data()["items"]:
				if str(item["id"]) == id:
					player.call("add_item", item.duplicate(true))
		server.call("grant", 1, {"sap": 3})
	var shop: Node = current_scene.get_node("HUD/ForgeShop")
	shop.call("open")
	await _wait(10)
	(shop.get("_tab_items") as Button).pressed.emit()
	await _wait(20)
	await _shot("objets" if with_items else "objets-vide")
	if with_items:
		(shop.get("sheet").get("_forge") as Button).pressed.emit()
		await _wait(20)
		await _shot("objets-enchante")
	shop.call("_close")
	await _wait(5)
