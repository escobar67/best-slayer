extends GdUnitTestSuite
## Annonces du HUD dans l'arène (audit complet du 2026-12-04, point 41) : quatre annonces simultanées ne se
## chevauchent pas, la plus prioritaire est en haut, la bande reste bornée ; le ramassage passe dans le bandeau (plus
## de texte flottant au milieu de l'écran) ; la carte-titre du boss est en bande haute.

var arena: Node
var hud: CanvasLayer


func before_test() -> void:
	arena = (load("res://src/levels/arena/arena.tscn") as PackedScene).instantiate()
	add_child(arena)
	await get_tree().physics_frame
	await get_tree().physics_frame
	hud = arena.get_node("HUD") as CanvasLayer


func after_test() -> void:
	get_tree().paused = false
	if is_instance_valid(arena):
		arena.queue_free()
	await get_tree().process_frame


func _titles() -> Array:
	return (hud.call("announce_rows") as Array).map(func(r: Dictionary) -> String: return (r["title"] as Label).text)


func test_four_simultaneous_announces_do_not_overlap() -> void:
	# Arrange
	var cfg: Dictionary = (hud.get("cfg") as Dictionary)["announce"]
	# Act
	hud.call("announce", "pickup", "Puissance brute", "+10 % de dégâts.")
	hud.call("announce", "wave", "VAGUE 3", "Dernière vague avant le boss !")
	hud.call("announce", "event", "Autel du Pacte", "")
	hud.call("announce", "boss", "Le Contremaître", "Il a repéré ton dash.")
	await get_tree().process_frame
	# Assert : bande bornée, boss en haut, ramassage (moins prioritaire) pas affiché
	var rows: Array = hud.call("announce_rows")
	assert_int(rows.size()).is_equal(int(cfg["max_visible"]))
	assert_array(_titles()).is_equal(["Le Contremaître", "VAGUE 3", "Autel du Pacte"])
	var rects: Array[Rect2] = []
	for row: Dictionary in rows:
		var plate := row["plate"] as Control
		assert_bool(plate.visible).is_true()
		rects.append(plate.get_global_rect())
	for i in rects.size():
		for j in range(i + 1, rects.size()):
			assert_bool(rects[i].intersects(rects[j])).override_failure_message(
				"lignes %d et %d se chevauchent : %s / %s" % [i, j, rects[i], rects[j]]).is_false()


## Audit AAA 2026-12-09, constat 11 : le ramassage quitte le bandeau du haut pour le fil du bas gauche.
func test_pickup_goes_to_the_bottom_left_feed_not_the_band_nor_the_world() -> void:
	# Arrange
	var player := get_tree().get_first_node_in_group("player")
	var world := player.get_parent()
	var before := world.find_children("*", "Label3D", false, false).size()
	# Act
	player.call("add_item", {"id": "test_p41", "name": "Puissance brute", "description": "+10 % de dégâts.",
		"rarity": "rare"})
	await get_tree().process_frame
	# Assert
	var feed: Control = hud.get("pickup_feed")
	assert_array(feed.call("titles")).contains(["Puissance brute"])
	assert_array(_titles()).not_contains(["Puissance brute"])
	var vp := hud.get_viewport().get_visible_rect().size
	var r := feed.get_global_rect()
	assert_bool(r.position.x < vp.x * 0.4 and r.end.y > vp.y * 0.7).override_failure_message(str(r)).is_true()
	assert_int(world.find_children("*", "Label3D", false, false).size()).is_equal(before)


func test_boss_title_card_sits_in_the_top_band() -> void:
	# Arrange
	var show: Control = null
	for n in hud.find_children("*", "Control", true, false):
		if n.has_method("show_intro"):
			show = n
	assert_object(show).is_not_null()
	# Act
	show.call("show_intro", {"name": "Le Contremaître", "epithet": "Maître des presses"}, null, 0.0)
	await get_tree().process_frame
	# Assert : toute la carte dans le quart haut de l'écran (le combat se joue au centre)
	var rect := (show.get("_card") as Control).get_global_rect()
	var view_h := hud.get_viewport().get_visible_rect().size.y
	assert_float(rect.end.y).is_less_equal(view_h * 0.27)
	var top := float(((hud.get("cfg") as Dictionary)["announce"] as Dictionary)["boss_top_px"])
	assert_float((show.get("_card") as Control).position.y).is_greater_equal(top - 1.0)   # hors grossissement d'entrée
