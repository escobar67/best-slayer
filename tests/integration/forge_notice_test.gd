extends GdUnitTestSuite
## Couvre : tâche de nuit du 2026-11-15, mission 2 — en partie, un bandeau compact et contrasté annonce que la forge
## est ouverte entre les vagues (l'ancien rappel gris clair passait inaperçu) ; il disparaît pendant une vague.

const Arena := preload("res://src/levels/arena/arena.tscn")
const Rng := preload("res://src/core/rng.gd")
const UiTheme := preload("res://src/ui/ui_theme.gd")

var arena: Node3D


func before_test() -> void:
	arena = Arena.instantiate()
	add_child(arena)
	await get_tree().physics_frame


func after_test() -> void:
	Rng.authority_override = -1
	get_tree().paused = false
	arena.queue_free()
	await get_tree().process_frame


func _notice() -> PanelContainer:
	return arena.get_node("HUD/ForgeShop").find_child("ForgeNotice", true, false) as PanelContainer


func test_notice_shows_between_waves_with_the_interact_key() -> void:
	var director: Node = arena.get_node("WaveManager")
	director.call("_enter", director.Phase.BREAK)
	arena.get_node("HUD/ForgeShop").call("_refresh")
	var notice := _notice()
	assert_bool(notice.visible).is_true()
	var title := notice.find_child("NoticeTitle", true, false) as Label
	var key := notice.find_child("NoticeKey", true, false) as Label
	assert_str(title.text).is_equal(tr("forge.available"))
	assert_str(key.text).contains(Settings.binding_label("interact", "kb"))
	# Lisible : titre doré (et non plus gris clair), taille d'au moins 20 px
	assert_object(title.get_theme_color("font_color")).is_equal(UiTheme.GOLD)
	assert_int(title.get_theme_font_size("font_size")).is_greater_equal(20)


func test_notice_hides_during_a_wave() -> void:
	var director: Node = arena.get_node("WaveManager")
	director.set("current_wave", 1)
	director.call("_enter", director.Phase.WAVE)
	arena.get_node("HUD/ForgeShop").call("_refresh")
	assert_bool(_notice().visible).is_false()
